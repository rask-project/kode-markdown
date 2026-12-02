#include "MarkdownPresenter.h"

#include "MarkdownLooks.h"

#include <Kode/Sdk/DocumentRef.h>

#include <QFuture>
#include <QPromise>
#include <QThreadPool>

namespace kode::plugins::markdown
{

namespace
{

// Past this many characters (a few thousand lines) the text is parsed on a worker: typing stays quick.
constexpr qsizetype parsedAside{qsizetype{256} * 1024};

QFuture<QList<sdk::LineLook>> lookAside(QString text, QUrl base)
{
    QPromise<QList<sdk::LineLook>> promise;
    QFuture<QList<sdk::LineLook>> future{promise.future()};
    QThreadPool::globalInstance()->start([promise = std::move(promise), text = std::move(text), base = std::move(base)](
                                         ) mutable {
        promise.start();
        promise.addResult(lookLines(text, base));
        promise.finish();
    });
    return future;
}

} // namespace

MarkdownPresenter::MarkdownPresenter(QObject *parent) : sdk::Presenter{parent}
{
    m_settle.setSingleShot(true);
    m_settle.setInterval(0);
    connect(&m_settle, &QTimer::timeout, this, &MarkdownPresenter::parse);
    connect(this, &sdk::Presenter::documentChanged, this, &MarkdownPresenter::follow);
}

void MarkdownPresenter::follow()
{
    disconnect(m_changed);
    disconnect(m_state);
    sdk::DocumentRef const *const ref{document()};
    if (ref != nullptr) {
        // Several edits at once (carets, a replace) are parsed once.
        m_changed = connect(ref, &sdk::DocumentRef::changed, &m_settle, qOverload<>(&QTimer::start));
        // Images are relative to the file: only its moving matters.
        m_state = connect(ref, &sdk::DocumentRef::stateChanged, this, [this] {
            if (document() != nullptr && document()->url() != m_url) {
                m_settle.start();
            }
        });
    }
    // Its first look at once, large or not: it opens formatted.
    m_url = ref != nullptr ? ref->url() : QUrl{};
    parsed(ref != nullptr ? lookLines(ref->text(), m_url) : QList<sdk::LineLook>{});
}

void MarkdownPresenter::parse()
{
    sdk::DocumentRef const *const ref{document()};
    if (ref == nullptr) {
        parsed({});
        return;
    }
    if (m_parsing >= 0) {
        // Asked again once the worker answers.
        return;
    }
    m_url = ref->url();
    if (ref->length() < parsedAside) {
        parsed(lookLines(ref->text(), m_url));
        return;
    }
    m_parsing = ref->version();
    lookAside(ref->text(), m_url).then(this, [this](QList<sdk::LineLook> looks) {
        const qint64 version{std::exchange(m_parsing, -1)};
        sdk::DocumentRef const *const ref{document()};
        if (ref == nullptr || ref->version() != version) {
            // Edited meanwhile: its lines moved; parsed again.
            m_settle.start();
            return;
        }
        parsed(std::move(looks));
    });
}

void MarkdownPresenter::parsed(QList<sdk::LineLook> looks)
{
    const auto lines{changedLines(m_looks, looks)};
    m_looks = std::move(looks);
    if (lines) {
        emit linesChanged(lines->first, lines->second);
    }
}

sdk::LineLook MarkdownPresenter::look(qint64 line)
{
    return line >= 0 && line < m_looks.size() ? m_looks.at(line) : sdk::LineLook{};
}

} // namespace kode::plugins::markdown
