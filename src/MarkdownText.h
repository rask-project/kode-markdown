#pragma once

#include "MarkdownLooks.h"
#include "Renderer.h"

#include <QList>
#include <QObject>
#include <QPointer>
#include <QQmlParserStatus>
#include <QQuickTextDocument>
#include <QString>
#include <QtQmlIntegration/qqmlintegration.h>

#include <functional>

class QTextDocumentFragment;

namespace kode::plugins::markdown
{

// The Renderer every MarkdownText shares: one page at most for all the views.
class Drawings : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
public:
    explicit Drawings(QObject *parent = nullptr) : QObject{parent} {}

    [[nodiscard]] Renderer &renderer() { return m_renderer; }

private:
    Renderer m_renderer;
};

// A stretch of Markdown as MarkdownView shows it, in its TextEdit's document:
// the text and, in it, the math and diagrams drawn so far, each an image at
// its size scaled down to the width (a drawing not drawn yet stays in its
// text, as source), by the views' shared Renderer (Drawings). One document:
// a selection crosses text and drawings, and markdownOf() gives its source.
class MarkdownText
    : public QObject
    , public QQmlParserStatus
{
    Q_OBJECT
    Q_INTERFACES(QQmlParserStatus)
    QML_ELEMENT
    Q_PROPERTY(QQuickTextDocument *document READ document WRITE setDocument NOTIFY documentChanged)
    Q_PROPERTY(QString markdown READ markdown WRITE setMarkdown NOTIFY markdownChanged)
public:
    explicit MarkdownText(QObject *parent = nullptr);
    ~MarkdownText() override;
    MarkdownText(const MarkdownText &) = delete;
    MarkdownText &operator=(const MarkdownText &) = delete;
    MarkdownText(MarkdownText &&) = delete;
    MarkdownText &operator=(MarkdownText &&) = delete;

    [[nodiscard]] QQuickTextDocument *document() const { return m_document; }
    void setDocument(QQuickTextDocument *document);
    [[nodiscard]] QString markdown() const { return m_markdown; }
    void setMarkdown(const QString &markdown);

    // The Markdown of the document's characters from `start` to `end`: whole
    // runs and drawings as written, a run's part as the document gives it.
    [[nodiscard]] Q_INVOKABLE QString markdownOf(qint32 start, qint32 end) const;
    // The same characters as they read (no Markdown marks; a drawing as written).
    [[nodiscard]] Q_INVOKABLE QString plainTextOf(qint32 start, qint32 end) const;
    // plainTextOf() on the clipboard as text, markdownOf() as text/markdown.
    Q_INVOKABLE void copy(qint32 start, qint32 end) const;

    void classBegin() override {}
    void componentComplete() override;

signals:
    void documentChanged();
    void markdownChanged();

private:
    struct Part {
        // Its Markdown; a drawing's image too: a file URL, its size in points.
        QString text;
        QString image;
        qint32 width{0};
        qint32 height{0};
        friend bool operator==(const Part &, const Part &) = default;
    };

    void parse();
    void update();
    void place(qsizetype from);
    // The parts the characters from `start` to `end` cross: a part's share by `textOf`, a
    // drawing's source; `asWritten`, a whole part's Markdown.
    [[nodiscard]] QString piecesOf(
        qint32 start,
        qint32 end,
        const std::function<QString(const QTextDocumentFragment &)> &textOf,
        bool asWritten = true
    ) const;

    QString m_markdown;
    QList<Drawing> m_drawings;
    QList<Part> m_parts;
    // Where each part starts in the document; a block break before each but the first.
    QList<qint32> m_starts;
    QPointer<QQuickTextDocument> m_document;
    Renderer *m_renderer{nullptr};
};

} // namespace kode::plugins::markdown
