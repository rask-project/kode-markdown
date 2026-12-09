#pragma once

#include "MarkdownLooks.h"
#include "Renderer.h"

#include <QAbstractListModel>
#include <QList>
#include <QQmlParserStatus>
#include <QString>
#include <QtQmlIntegration/qqmlintegration.h>

namespace kode::plugins::markdown
{

// The Renderer every MarkdownParts shares: one page at most for all the views.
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

// A stretch of Markdown as MarkdownView shows it: runs of text and, between
// them, the math and diagrams drawn so far (a drawing not drawn yet stays in
// its text, as source), by the views' shared Renderer (Drawings).
class MarkdownParts
    : public QAbstractListModel
    , public QQmlParserStatus
{
    Q_OBJECT
    Q_INTERFACES(QQmlParserStatus)
    QML_ELEMENT
    Q_PROPERTY(QString markdown READ markdown WRITE setMarkdown NOTIFY markdownChanged)
public:
    enum Role : quint16 {
        TextRole = Qt::UserRole + 1,
        ImageRole,
        ImageWidthRole,
        ImageHeightRole,
    };
    Q_ENUM(Role)

    explicit MarkdownParts(QObject *parent = nullptr);
    ~MarkdownParts() override;
    MarkdownParts(const MarkdownParts &) = delete;
    MarkdownParts &operator=(const MarkdownParts &) = delete;
    MarkdownParts(MarkdownParts &&) = delete;
    MarkdownParts &operator=(MarkdownParts &&) = delete;

    [[nodiscard]] QString markdown() const { return m_markdown; }
    void setMarkdown(const QString &markdown);

    [[nodiscard]] qint32 rowCount(const QModelIndex &parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, qint32 role) const override;
    [[nodiscard]] QHash<qint32, QByteArray> roleNames() const override;

    void classBegin() override {}
    void componentComplete() override;

signals:
    void markdownChanged();

private:
    struct Part {
        // Markdown, or an image's file URL with its size in points.
        QString text;
        QString source;
        qint32 width{0};
        qint32 height{0};
        friend bool operator==(const Part &, const Part &) = default;
    };

    void parse();
    void update();

    QString m_markdown;
    QList<Drawing> m_drawings;
    QList<Part> m_parts;
    Renderer *m_renderer{nullptr};
};

} // namespace kode::plugins::markdown
