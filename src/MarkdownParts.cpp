#include "MarkdownParts.h"

#include <QQmlEngine>

#include <algorithm>
#include <ranges>

using namespace Qt::StringLiterals;

namespace kode::plugins::markdown
{

namespace
{

// Where each line starts, and past the text's end.
QList<qsizetype> lineStarts(const QString &text)
{
    QList<qsizetype> starts{0};
    for (qsizetype at{text.indexOf(u'\n')}; at >= 0; at = text.indexOf(u'\n', at + 1)) {
        starts.emplace_back(at + 1);
    }
    starts.emplace_back(text.size() + 1);
    return starts;
}

} // namespace

MarkdownParts::MarkdownParts(QObject *parent) : QAbstractListModel{parent} {}

MarkdownParts::~MarkdownParts()
{
    if (m_renderer != nullptr) {
        m_renderer->forget(this);
    }
}

void MarkdownParts::componentComplete()
{
    QQmlEngine *const engine{qmlEngine(this)};
    if (engine != nullptr) {
        m_renderer = &engine->singletonInstance<Drawings *>("KodePlugins.Markdown", "Drawings")->renderer();
        connect(m_renderer, &Renderer::drawn, this, &MarkdownParts::update);
        connect(m_renderer, &Renderer::styleChanged, this, &MarkdownParts::update);
    }
    parse();
}

void MarkdownParts::setMarkdown(const QString &markdown)
{
    if (markdown == m_markdown) {
        return;
    }
    m_markdown = markdown;
    emit markdownChanged();
    if (m_renderer != nullptr) {
        parse();
    }
}

void MarkdownParts::parse()
{
    m_drawings = markdown::parse(m_markdown).drawings;
    update();
}

void MarkdownParts::update()
{
    const QList<std::optional<DrawnImage>> images{
        m_renderer != nullptr ? m_renderer->images(m_drawings, this) : QList<std::optional<DrawnImage>>{}
    };
    const QList<qsizetype> starts{lineStarts(m_markdown)};
    const auto textOf{[this, &starts](qint32 first, qint32 end) {
        const qsizetype from{starts.at(std::min<qsizetype>(first, starts.size() - 1))};
        const qsizetype to{std::min(starts.at(std::min<qsizetype>(end, starts.size() - 1)) - 1, m_markdown.size())};
        return from < to ? m_markdown.sliced(from, to - from) : QString{};
    }};
    QList<Part> parts;
    qint32 line{0};
    for (const auto &[drawing, image] : std::views::zip(m_drawings, images)) {
        if (!image) {
            continue;
        }
        if (QString text{textOf(line, drawing.first)}; !text.trimmed().isEmpty()) {
            parts.emplace_back(Part{.text = std::move(text), .source = {}, .width = 0, .height = 0});
        }
        parts.emplace_back(Part{.text = {}, .source = image->source, .width = image->width, .height = image->height});
        line = drawing.last + 1;
    }
    if (QString text{textOf(line, static_cast<qint32>(starts.size()) - 1)};
        !text.trimmed().isEmpty() || parts.isEmpty()) {
        parts.emplace_back(Part{.text = std::move(text), .source = {}, .width = 0, .height = 0});
    }

    // Rows kept where they can be: a reply streams in at its end.
    const qsizetype kept{std::min(parts.size(), m_parts.size())};
    for (qsizetype row{0}; row < kept; ++row) {
        if (parts.at(row) != m_parts.at(row)) {
            m_parts[row] = parts.at(row);
            emit dataChanged(index(static_cast<qint32>(row)), index(static_cast<qint32>(row)));
        }
    }
    if (parts.size() < m_parts.size()) {
        beginRemoveRows({}, static_cast<qint32>(kept), static_cast<qint32>(m_parts.size() - 1));
        m_parts.resize(kept);
        endRemoveRows();
    } else if (parts.size() > m_parts.size()) {
        beginInsertRows({}, static_cast<qint32>(kept), static_cast<qint32>(parts.size() - 1));
        m_parts.append(parts.sliced(kept));
        endInsertRows();
    }
}

qint32 MarkdownParts::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : static_cast<qint32>(m_parts.size());
}

QVariant MarkdownParts::data(const QModelIndex &index, qint32 role) const
{
    if (!index.isValid() || index.row() >= m_parts.size()) {
        return {};
    }
    const Part &part{m_parts.at(index.row())};
    switch (role) {
    case TextRole:
        return part.text;
    case ImageRole:
        return part.source;
    case ImageWidthRole:
        return part.width;
    case ImageHeightRole:
        return part.height;
    default:
        return {};
    }
}

QHash<qint32, QByteArray> MarkdownParts::roleNames() const
{
    return {
        {TextRole, "text"},
        {ImageRole, "image"},
        {ImageWidthRole, "imageWidth"},
        {ImageHeightRole, "imageHeight"},
    };
}

} // namespace kode::plugins::markdown
