#pragma once

#include "MarkdownLooks.h"

#include <QByteArray>
#include <QString>

#include <expected>
#include <functional>
#include <memory>

namespace kode::plugins::markdown
{

// How drawings look: the text's color and size, the theme, pixels per point.
struct DrawStyle {
    QString color;
    qreal fontSize{15.0};
    qreal scale{2.0};
    bool dark{false};
    friend bool operator==(const DrawStyle &, const DrawStyle &) = default;
};

struct Drawn {
    QByteArray png;
    // In points.
    qint32 width{0};
    qint32 height{0};
};

// A hidden WKWebView (the system's WebKit) with MathJax and Mermaid from the
// plugin's resources, each evaluated when first needed: draws one thing at a
// time into a PNG.
class WebPage
{
public:
    using Done = std::function<void(std::expected<Drawn, QString>)>;

    WebPage();
    ~WebPage();
    WebPage(const WebPage &) = delete;
    WebPage &operator=(const WebPage &) = delete;
    WebPage(WebPage &&) = delete;
    WebPage &operator=(WebPage &&) = delete;

    // On the GUI thread; `done` there too, once (maybe after the page is gone: guard what it uses).
    void draw(DrawingKind kind, const QString &code, const DrawStyle &style, const Done &done);
    // Its web content's process ended: it draws nothing more.
    [[nodiscard]] bool broken() const;

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace kode::plugins::markdown
