#include "Renderer.h"

#include <QImageReader>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

using namespace Qt::StringLiterals;
namespace markdown = kode::plugins::markdown;

namespace
{

markdown::Drawing drawing(markdown::DrawingKind kind, const QString &code)
{
    return {.code = code, .first = 0, .last = 0, .from = 0, .to = 0, .kind = kind};
}

// Asked until drawn or failed (a failure stays none).
std::optional<markdown::DrawnImage> drawn(markdown::Renderer &renderer, const markdown::Drawing &wanted)
{
    QSignalSpy spy{&renderer, &markdown::Renderer::drawn};
    if (auto image{renderer.images({wanted}).constFirst()}) {
        return image;
    }
    if (!spy.wait(30000)) {
        return std::nullopt;
    }
    return renderer.images({wanted}).constFirst();
}

} // namespace

class TestRenderer : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

    void drawsMath()
    {
        markdown::Renderer renderer;
        const auto image{drawn(renderer, drawing(markdown::DrawingKind::Math, u"\\frac{1}{3} + \\sqrt{x}"_s))};
        QVERIFY(image.has_value());
        QVERIFY(image->width > 0 && image->height > 0);
        // At two pixels a point.
        const QSize pixels{QImageReader{QUrl{image->source}.toLocalFile()}.size()};
        QCOMPARE(pixels.width(), image->width * 2);
    }

    void drawsDiagrams()
    {
        markdown::Renderer renderer;
        const auto flowchart{drawn(
            renderer,
            drawing(markdown::DrawingKind::Diagram, u"flowchart LR\n  A[Start] --> B{Is it?}\n  B -->|Yes| C[OK]\n"_s)
        )};
        QVERIFY(flowchart.has_value());
        QVERIFY(flowchart->width > flowchart->height);
        const auto sequence{
            drawn(renderer, drawing(markdown::DrawingKind::Diagram, u"sequenceDiagram\n  Alice->>Bob: Hello\n"_s))
        };
        QVERIFY(sequence.has_value());
    }

    void failuresStayText()
    {
        markdown::Renderer renderer;
        QVERIFY(!drawn(renderer, drawing(markdown::DrawingKind::Diagram, u"flowchart LR\n  A -->\n"_s)).has_value());
        QVERIFY(!drawn(renderer, drawing(markdown::DrawingKind::Math, u"\\frac{1}{"_s)).has_value());
    }

    void drawnOnceThenFromFiles()
    {
        const markdown::Drawing wanted{drawing(markdown::DrawingKind::Math, u"a^2 + b^2 = c^2"_s)};
        std::optional<markdown::DrawnImage> first;
        {
            markdown::Renderer renderer;
            first = drawn(renderer, wanted);
            QVERIFY(first.has_value());
        }
        // Another renderer finds the file: no page needed.
        markdown::Renderer renderer;
        const auto again{renderer.images({wanted}).constFirst()};
        QVERIFY(again.has_value());
        QCOMPARE(again->source, first->source);
        QCOMPARE(again->width, first->width);
    }
};

QTEST_MAIN(TestRenderer)
#include "tst_renderer.moc"
