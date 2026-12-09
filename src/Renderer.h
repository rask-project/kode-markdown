#pragma once

#include "MarkdownLooks.h"
#include "WebPage.h"

#include <QHash>
#include <QList>
#include <QObject>
#include <QString>
#include <QTimer>

#include <memory>
#include <optional>

namespace kode::plugins::markdown
{

// A drawing's image: a file URL, its size in points.
struct DrawnImage {
    QString source;
    qint32 width{0};
    qint32 height{0};
};

// Math and diagrams as images, drawn by a WebPage made when one is missing
// and closed once idle; kept in files named by what they draw (and how), so a
// document opened again needs no page.
class Renderer : public QObject
{
    Q_OBJECT
public:
    explicit Renderer(QObject *parent = nullptr);
    ~Renderer() override;
    Renderer(const Renderer &) = delete;
    Renderer &operator=(const Renderer &) = delete;
    Renderer(Renderer &&) = delete;
    Renderer &operator=(Renderer &&) = delete;

    // Each of `wanted`'s images, when drawn already (else none: not yet, or it
    // failed); the missing ones drawn in turn (drawn() after each), those
    // `owner` asked before and not wanted now forgotten.
    [[nodiscard]] QList<std::optional<DrawnImage>> images(const QList<Drawing> &wanted, const void *owner = nullptr);
    // What `owner` asked and is not drawn yet, forgotten.
    void forget(const void *owner);

signals:
    void drawn();
    // The appearance changed: every image is asked again.
    void styleChanged();

private:
    struct Job {
        QString key;
        QString code;
        const void *owner{nullptr};
        DrawingKind kind{DrawingKind::Math};
    };

    [[nodiscard]] QString keyOf(const Drawing &drawing) const;
    // The image in the cache folder, when there is one.
    [[nodiscard]] std::optional<DrawnImage> stored(const QString &key) const;
    void updateStyle();
    void next();
    void finished(const Job &job, const std::expected<Drawn, QString> &result);

    QString m_folder;
    DrawStyle m_style;
    // By key: drawn, or failed (none).
    QHash<QString, std::optional<DrawnImage>> m_known;
    QList<Job> m_queue;
    std::unique_ptr<WebPage> m_page;
    // A short wait before drawing: typing in a block asks again with each key.
    QTimer m_wait;
    // The page closed once nothing is drawn for a while.
    QTimer m_idle;
    bool m_drawing{false};
};

} // namespace kode::plugins::markdown
