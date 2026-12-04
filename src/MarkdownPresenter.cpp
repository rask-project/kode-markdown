#include "MarkdownPresenter.h"

#include <Kode/Sdk/DocumentRef.h>

#include <QFuture>
#include <QPromise>
#include <QThreadPool>

#include <ranges>

namespace kode::plugins::markdown
{

namespace
{

// Past this many characters (a few thousand lines) the text is parsed on a worker: typing stays quick.
constexpr qsizetype parsedAside{qsizetype{256} * 1024};

QFuture<Parsed> lookAside(QString text, QUrl base)
{
    QPromise<Parsed> promise;
    QFuture<Parsed> future{promise.future()};
    QThreadPool::globalInstance()->start([promise = std::move(promise), text = std::move(text), base = std::move(base)](
                                         ) mutable {
        promise.start();
        promise.addResult(markdown::parse(text, base));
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
    connect(&m_renderer, &Renderer::drawn, this, &MarkdownPresenter::show);
    connect(&m_renderer, &Renderer::styleChanged, this, &MarkdownPresenter::show);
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
    parsed(ref != nullptr ? markdown::parse(ref->text(), m_url) : Parsed{});
}

void MarkdownPresenter::parse()
{
    sdk::DocumentRef const *const ref{document()};
    if (ref == nullptr) {
        parsed(Parsed{});
        return;
    }
    if (m_parsing >= 0) {
        // Asked again once the worker answers.
        return;
    }
    m_url = ref->url();
    if (ref->length() < parsedAside) {
        parsed(markdown::parse(ref->text(), m_url));
        return;
    }
    m_parsing = ref->version();
    lookAside(ref->text(), m_url).then(this, [this](Parsed looks) {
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

void MarkdownPresenter::parsed(Parsed parsed)
{
    m_parsed = std::move(parsed.looks);
    m_drawings = std::move(parsed.drawings);
    show();
}

void MarkdownPresenter::show()
{
    QList<sdk::LineLook> looks{m_parsed};
    const QList<std::optional<DrawnImage>> images{m_renderer.images(m_drawings)};
    for (const auto &[drawing, image] : std::views::zip(m_drawings, images)) {
        if (image) {
            showDrawing(looks, drawing, image->source, image->width, image->height);
        }
    }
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
