#include <QGuiApplication>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickTextDocument>
#include <QStandardPaths>
#include <QTest>
#include <QTextDocument>

#include <memory>

using namespace Qt::StringLiterals;

namespace
{

const QString message{u"Two diagrams:\n"
                      "\n"
                      "```mermaid\n"
                      "flowchart LR\n"
                      "  A --> B\n"
                      "```\n"
                      "\n"
                      "Between **them**.\n"
                      "\n"
                      "```mermaid\n"
                      "sequenceDiagram\n"
                      "  Alice->>Bob: Hello\n"
                      "```\n"
                      "\n"
                      "The end."_s};

QString markdownOf(QObject *view, qint32 start, qint32 end)
{
    QObject *const content{view->property("content").value<QObject *>()};
    QString text;
    QMetaObject::invokeMethod(
        content,
        "markdownOf",
        Q_RETURN_ARG(QString, text),
        Q_ARG(qint32, start),
        Q_ARG(qint32, end)
    );
    return text;
}

} // namespace

class TestView : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

    // A16: one text, its drawings images in it; a selection's Markdown as written. MarkdownView's
    // TextEdit and MarkdownText: Rask's modules are Kode's, not the SDK's.
    void selectsAcrossDrawings()
    {
        QQmlEngine engine;
        for (const QString &folder : QString{KODE_QML_DIRS}.split(u'|', Qt::SkipEmptyParts)) {
            engine.addImportPath(folder);
        }
        QQmlComponent component{&engine};
        component.setData(
            "import QtQuick\nimport KodePlugins.Markdown\n"
            "TextEdit { id: view; property string markdown; width: 600; wrapMode: TextEdit.Wrap; textFormat: "
            "TextEdit.MarkdownText;\n"
            "readonly property MarkdownText content: MarkdownText { document: view.textDocument; markdown: "
            "view.markdown } }",
            QUrl{u"file:///view.qml"_s}
        );
        std::unique_ptr<QObject> view{component.create()};
        QVERIFY2(view != nullptr, qPrintable(component.errorString()));
        view->setProperty("markdown", message);

        QTextDocument *const document{view->property("textDocument").value<QQuickTextDocument *>()->textDocument()};
        const auto images{[document] { return document->toPlainText().count(QChar::ObjectReplacementCharacter); }};
        QTRY_COMPARE_WITH_TIMEOUT(images(), 2, 30000);
        const QString shown{document->toPlainText()};
        QVERIFY(shown.startsWith(u"Two diagrams:"_s));
        QVERIFY(shown.contains(u"Between them."_s));
        QVERIFY(!shown.contains(u"flowchart"_s));
        QVERIFY(view->property("height").toReal() > 100);

        const qint32 last{document->characterCount() - 1};
        QCOMPARE(markdownOf(view.get(), 0, last), message);
        const qint32 first{static_cast<qint32>(shown.indexOf(QChar::ObjectReplacementCharacter))};
        QCOMPARE(markdownOf(view.get(), first, first + 1), u"```mermaid\nflowchart LR\n  A --> B\n```"_s);
        const qint32 second{static_cast<qint32>(shown.lastIndexOf(QChar::ObjectReplacementCharacter))};
        QCOMPARE(
            markdownOf(view.get(), first, second + 1),
            u"```mermaid\nflowchart LR\n  A --> B\n```\n\nBetween **them**.\n\n```mermaid\nsequenceDiagram\n  "
            "Alice->>Bob: Hello\n```"_s
        );

        // Streaming on: the drawings kept, the text after them grows.
        view->setProperty("markdown", message + u" More."_s);
        QTRY_VERIFY(document->toPlainText().endsWith(u"The end. More."_s));
        QCOMPARE(images(), 2);
    }
};

QTEST_MAIN(TestView)
#include "tst_view.moc"
