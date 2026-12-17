#include "MarkdownText.h"

#include "Html.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QImage>
#include <QMimeData>
#include <QQmlEngine>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextDocumentFragment>
#include <QTextImageFormat>
#include <QUrl>

#include <algorithm>
#include <ranges>

using namespace Qt::StringLiterals;

namespace kode::plugins::markdown
{

namespace
{

// Without the line breaks around it: a run's paragraphs are apart by blank lines.
QString withoutBlankLines(const QString &text)
{
    const auto shown{[](QChar character) { return character != u'\n'; }};
    const auto first{std::ranges::find_if(text, shown)};
    if (first == text.end()) {
        return {};
    }
    const auto last{std::ranges::find_if(text | std::views::reverse, shown).base()};
    return text.sliced(std::distance(text.begin(), first), std::distance(first, last));
}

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

constexpr qreal kDrawingMargin{8};

} // namespace

MarkdownText::MarkdownText(QObject *parent) : QObject{parent} {}

MarkdownText::~MarkdownText()
{
    if (m_renderer != nullptr) {
        m_renderer->forget(this);
    }
}

void MarkdownText::componentComplete()
{
    QQmlEngine *const engine{qmlEngine(this)};
    if (engine != nullptr) {
        m_renderer = &engine->singletonInstance<Drawings *>("KodePlugins.Markdown", "Drawings")->renderer();
        connect(m_renderer, &Renderer::drawn, this, &MarkdownText::update);
        connect(m_renderer, &Renderer::styleChanged, this, &MarkdownText::update);
    }
    parse();
}

void MarkdownText::setDocument(QQuickTextDocument *document)
{
    if (document == m_document) {
        return;
    }
    m_document = document;
    m_parts.clear();
    m_starts.clear();
    if (m_document != nullptr) {
        m_document->textDocument()->setUndoRedoEnabled(false);
    }
    emit documentChanged();
    update();
}

void MarkdownText::setMarkdown(const QString &markdown)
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

void MarkdownText::parse()
{
    m_drawings = markdown::parse(m_markdown).drawings;
    update();
}

void MarkdownText::update()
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
            parts.emplace_back(Part{.text = std::move(text), .image = {}, .width = 0, .height = 0});
        }
        parts.emplace_back(Part{
            .text = textOf(drawing.first, drawing.last + 1),
            .image = image->source,
            .width = image->width,
            .height = image->height,
        });
        line = drawing.last + 1;
    }
    if (QString text{textOf(line, static_cast<qint32>(starts.size()) - 1)}; !text.trimmed().isEmpty()) {
        parts.emplace_back(Part{.text = std::move(text), .image = {}, .width = 0, .height = 0});
    }

    // Placed again from the first part that changed: a reply streams in at its end.
    const auto [changed, unused]{std::ranges::mismatch(parts, m_parts)};
    const qsizetype from{std::distance(parts.begin(), changed)};
    if (from == parts.size() && parts.size() == m_parts.size() && m_starts.size() == m_parts.size()) {
        return;
    }
    m_parts = std::move(parts);
    place(std::min(from, m_starts.size()));
}

void MarkdownText::place(qsizetype from)
{
    if (m_document == nullptr) {
        return;
    }
    QTextDocument *const document{m_document->textDocument()};
    QTextCursor cursor{document};
    cursor.beginEditBlock();
    cursor.setPosition(from == 0 ? 0 : m_starts.at(from) - 1);
    cursor.movePosition(QTextCursor::End, QTextCursor::KeepAnchor);
    cursor.removeSelectedText();
    if (from == 0) {
        cursor.setBlockFormat(QTextBlockFormat{});
        cursor.setBlockCharFormat(QTextCharFormat{});
    }
    m_starts.resize(from);
    for (const Part &part : m_parts | std::views::drop(from)) {
        QTextBlockFormat block{};
        if (!part.image.isEmpty()) {
            block.setTopMargin(kDrawingMargin);
            block.setBottomMargin(kDrawingMargin);
        }
        if (!m_starts.isEmpty()) {
            cursor.insertBlock(block, QTextCharFormat{});
        } else {
            cursor.setBlockFormat(block);
        }
        m_starts.emplace_back(cursor.position());
        if (part.image.isEmpty()) {
            cursor.insertMarkdown(importable(part.text));
            continue;
        }
        // Its height known at once: the image read here, its width scaled down to the text's.
        const QUrl source{part.image};
        if (!document->resource(QTextDocument::ImageResource, source).isValid()) {
            document->addResource(QTextDocument::ImageResource, source, QImage{source.toLocalFile()});
        }
        QTextImageFormat image{};
        image.setName(part.image);
        image.setWidth(part.width);
        image.setMaximumWidth(QTextLength{QTextLength::PercentageLength, 100});
        cursor.insertImage(image);
    }
    cursor.endEditBlock();
}

QString MarkdownText::markdownOf(qint32 start, qint32 end) const
{
    return piecesOf(start, end, [](const QTextDocumentFragment &fragment) { return fragment.toMarkdown().trimmed(); });
}

QString MarkdownText::plainTextOf(qint32 start, qint32 end) const
{
    return piecesOf(
        start,
        end,
        [](const QTextDocumentFragment &fragment) { return withoutBlankLines(fragment.toPlainText()); },
        false
    );
}

QString MarkdownText::piecesOf(
    qint32 start,
    qint32 end,
    const std::function<QString(const QTextDocumentFragment &)> &textOf,
    bool asWritten
) const
{
    if (m_document == nullptr || m_starts.size() != m_parts.size()) {
        return {};
    }
    QTextDocument *const document{m_document->textDocument()};
    const qint32 last{document->characterCount() - 1};
    start = std::clamp(start, 0, last);
    end = std::clamp(end, start, last);
    if (asWritten && start == 0 && end == last) {
        return m_markdown;
    }
    QStringList pieces;
    for (qsizetype index{0}; index < m_parts.size(); ++index) {
        const qint32 partStart{m_starts.at(index)};
        const qint32 partEnd{index + 1 < m_starts.size() ? m_starts.at(index + 1) - 1 : last};
        if (end <= partStart || start >= partEnd) {
            continue;
        }
        const Part &part{m_parts.at(index)};
        // A drawing has no text but its source; a whole run as written.
        if (!part.image.isEmpty() || (asWritten && start <= partStart && end >= partEnd)) {
            pieces.emplace_back(asWritten ? part.text : part.text.trimmed());
            continue;
        }
        QTextCursor cursor{document};
        cursor.setPosition(std::max(start, partStart));
        cursor.setPosition(std::min(end, partEnd), QTextCursor::KeepAnchor);
        pieces.emplace_back(textOf(cursor.selection()));
    }
    return pieces.join(u'\n');
}

void MarkdownText::copy(qint32 start, qint32 end) const
{
    const QString text{plainTextOf(start, end)};
    if (text.isEmpty()) {
        return;
    }
    auto data{std::make_unique<QMimeData>()};
    data->setText(text);
    data->setData(u"text/markdown"_s, markdownOf(start, end).toUtf8());
    // The clipboard owns it.
    QGuiApplication::clipboard()->setMimeData(data.release());
}

} // namespace kode::plugins::markdown
