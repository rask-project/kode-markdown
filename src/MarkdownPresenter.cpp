#include "MarkdownPresenter.h"

#include "MarkdownLooks.h"

#include <Kode/Sdk/DocumentRef.h>

namespace kode::plugins::markdown
{

MarkdownPresenter::MarkdownPresenter(QObject *parent) : sdk::Presenter{parent}
{
    connect(this, &sdk::Presenter::documentChanged, this, &MarkdownPresenter::follow);
}

void MarkdownPresenter::follow()
{
    disconnect(m_changed);
    disconnect(m_state);
    sdk::DocumentRef const *const ref{document()};
    if (ref != nullptr) {
        m_changed = connect(ref, &sdk::DocumentRef::changed, this, &MarkdownPresenter::parse);
        m_state = connect(ref, &sdk::DocumentRef::stateChanged, this, &MarkdownPresenter::parse);
    }
    parse();
}

void MarkdownPresenter::parse()
{
    sdk::DocumentRef const *const ref{document()};
    QList<sdk::LineLook> looks{ref != nullptr ? lookLines(ref->text(), ref->url()) : QList<sdk::LineLook>{}};
    if (looks == m_looks) {
        return;
    }
    m_looks = std::move(looks);
    emit changed();
}

sdk::LineLook MarkdownPresenter::look(qint64 line)
{
    return line >= 0 && line < m_looks.size() ? m_looks.at(line) : sdk::LineLook{};
}

} // namespace kode::plugins::markdown
