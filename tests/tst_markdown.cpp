#include "Editing.h"
#include "Html.h"
#include "MarkdownLooks.h"

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using kode::sdk::LineLook;
namespace markdown = kode::plugins::markdown;
namespace editing = kode::plugins::markdown::editing;

namespace
{

// The line's characters of `style`, as a string ("**a**" → Hidden "****").
QString styled(const QString &line, const LineLook &look, quint32 style)
{
    QString out;
    for (const LineLook::Span &span : look.spans) {
        if ((span.style & style) != 0U) {
            out += line.sliced(span.start, span.length);
        }
    }
    return out;
}

QString applied(const QString &text, const editing::Result &result)
{
    QString out{text};
    for (auto edit{result.edits.crbegin()}; edit != result.edits.crend(); ++edit) {
        out.replace(edit->position, edit->count, edit->text);
    }
    return out;
}

} // namespace

class TestMarkdown : public QObject
{
    Q_OBJECT

private slots:
    void changedLinesAreTheOnesThatLookOtherwise()
    {
        const QList<LineLook> before{markdown::lookLines(u"# One\nplain\n**two**\nplain\n"_s)};
        QCOMPARE(markdown::changedLines(before, before), std::nullopt);

        // A heading made plain: only its line.
        const QList<LineLook> plain{markdown::lookLines(u"One\nplain\n**two**\nplain\n"_s)};
        QCOMPARE(markdown::changedLines(before, plain), (std::pair<qsizetype, qsizetype>{0, 0}));

        // A line added in the middle: from it, the lines after it alike.
        const QList<LineLook> added{markdown::lookLines(u"# One\nplain\n*new*\n**two**\nplain\n"_s)};
        QCOMPARE(markdown::changedLines(before, added), (std::pair<qsizetype, qsizetype>{2, 2}));

        // A fence opened: every line after it (the empty last one looks alike).
        const QList<LineLook> fenced{markdown::lookLines(u"# One\n```\n**two**\nplain\n"_s)};
        const auto fence{markdown::changedLines(before, fenced)};
        QVERIFY(fence.has_value());
        QCOMPARE(fence->first, 1);
        QCOMPARE(fence->second, 3);

        // Lines gone at the end: the last one left.
        const QList<LineLook> shorter{before.first(2)};
        QCOMPARE(markdown::changedLines(before, shorter), (std::pair<qsizetype, qsizetype>{1, 1}));
        QCOMPARE(markdown::changedLines(before, {}), std::nullopt);
    }

    void emphasisHidesItsMarkers()
    {
        const QString line{u"a **bold** and *it* ~~gone~~ ==mark== `code`"_s};
        const QList<LineLook> looks{markdown::lookLines(line)};
        QCOMPARE(looks.size(), 1);
        QCOMPARE(styled(line, looks.at(0), LineLook::Hidden), u"******~~~~====``"_s);
        QCOMPARE(styled(line, looks.at(0), LineLook::Bold), u"bold"_s);
        QCOMPARE(styled(line, looks.at(0), LineLook::Italic), u"it"_s);
        QCOMPARE(styled(line, looks.at(0), LineLook::Strikethrough), u"gone"_s);
        QCOMPARE(styled(line, looks.at(0), LineLook::Highlight), u"mark"_s);
        QCOMPARE(styled(line, looks.at(0), LineLook::Code), u"code"_s);
    }

    void headings()
    {
        const QString text{u"# One\n\nTwo\n---\n\n###### Six ##\n"_s};
        const QList<LineLook> looks{markdown::lookLines(text)};
        QCOMPARE(looks.at(0).heading, 1);
        QCOMPARE(styled(u"# One"_s, looks.at(0), LineLook::Hidden), u"# "_s);
        QCOMPARE(looks.at(2).heading, 2);
        QCOMPARE(looks.at(3).heading, 0);
        QCOMPARE(styled(u"---"_s, looks.at(3), LineLook::Hidden), u"---"_s);
        QCOMPARE(looks.at(3).block, 0U);
        QCOMPARE(looks.at(5).heading, 6);
    }

    void links()
    {
        const QString line{u"see [the site](https://example.org \"t\") and [[Notes]] or www.example.org"_s};
        const LineLook look{markdown::lookLines(line).at(0)};
        QCOMPARE(styled(line, look, LineLook::Link), u"the siteNoteswww.example.org"_s);
        QCOMPARE(look.targets.size(), 3);
        QCOMPARE(look.targets.at(0).target, u"https://example.org"_s);
        QCOMPARE(line.sliced(look.targets.at(0).start, look.targets.at(0).length), u"the site"_s);
        QCOMPARE(look.targets.at(1).target, u"Notes.md"_s);
        QVERIFY(look.targets.at(2).target.startsWith("http"_L1));
    }

    void listsAndTasks()
    {
        const QString text{u"- one\n  - two\n- [ ] todo\n- [x] done\n1. first\n"_s};
        const QList<LineLook> looks{markdown::lookLines(text)};
        QCOMPARE(looks.at(0).marks.size(), 1);
        QCOMPARE(looks.at(0).marks.at(0).kind, LineLook::Mark::Bullet);
        QCOMPARE(looks.at(0).marks.at(0).level, 0);
        QCOMPARE(looks.at(1).marks.at(0).start, 2);
        QCOMPARE(looks.at(1).marks.at(0).level, 1);
        const auto task{looks.at(2).marks.at(0)};
        QCOMPARE(task.kind, LineLook::Mark::Task);
        QCOMPARE(task.start, 2);
        QCOMPARE(task.replacement, u"[x]"_s);
        QCOMPARE(looks.at(3).marks.at(0).kind, LineLook::Mark::DoneTask);
        QCOMPARE(looks.at(3).marks.at(0).replacement, u"[ ]"_s);
        QVERIFY(looks.at(4).marks.isEmpty());
    }

    void quotesAndAlerts()
    {
        const QString text{u"> quoted\n> > deeper\n\n> [!NOTE]\n> careful\n"_s};
        const QList<LineLook> looks{markdown::lookLines(text)};
        QCOMPARE(looks.at(0).marks.size(), 1);
        QCOMPARE(looks.at(0).marks.at(0).kind, LineLook::Mark::QuoteBar);
        QCOMPARE(looks.at(1).marks.size(), 2);
        QCOMPARE(styled(u"> [!NOTE]"_s, looks.at(3), LineLook::Bold), u"NOTE"_s);
        QCOMPARE(styled(u"> [!NOTE]"_s, looks.at(3), LineLook::Hidden), u"[!]"_s);
        QCOMPARE(looks.at(4).marks.size(), 1);
    }

    void codeBlocks()
    {
        const QString text{u"```cpp\nint a{*b};\n\nreturn;\n```\nafter\n"_s};
        const QList<LineLook> looks{markdown::lookLines(text)};
        for (qsizetype line{0}; line <= 4; ++line) {
            QCOMPARE(looks.at(line).block, LineLook::CodeBlock);
        }
        QVERIFY(looks.at(1).spans.isEmpty());
        QCOMPARE(looks.at(5).block, 0U);
        QCOMPARE(styled(u"```cpp"_s, looks.at(0), LineLook::Faint), u"```cpp"_s);
    }

    void tables()
    {
        const QString text{u"| a | long header |\n|---|---|\n| **wide cell** | b |\n"_s};
        const QList<LineLook> looks{markdown::lookLines(text)};
        QCOMPARE(looks.at(0).block, LineLook::TableRow | LineLook::TableTop | LineLook::TableHeader);
        QCOMPARE(looks.at(1).block, LineLook::TableRow | LineLook::Collapsed);
        QCOMPARE(looks.at(2).block, LineLook::TableRow);
        QCOMPARE(looks.at(0).marks.size(), 3);
        QCOMPARE(looks.at(2).marks.size(), 3);
        // "a" (1 shown) under "wide cell" (9 shown): 8 columns more; "b" under " long header ".
        QCOMPARE(looks.at(0).pads.at(0).columns, 8);
        QVERIFY(!looks.at(2).pads.isEmpty());
    }

    void ruleMathFootnotesAndFrontMatter()
    {
        const QString text{u"---\ntitle: x\n---\n\nE $x^2$ note[^1]\n\n***\n\n[^1]: The note.\n"_s};
        const QList<LineLook> looks{markdown::lookLines(text)};
        QCOMPARE(styled(u"title: x"_s, looks.at(1), LineLook::Faint), u"title: x"_s);
        QCOMPARE(looks.at(0).block, 0U);
        const QString line{u"E $x^2$ note[^1]"_s};
        QCOMPARE(styled(line, looks.at(4), LineLook::Math), u"x^2"_s);
        QCOMPARE(styled(line, looks.at(4), LineLook::Superscript), u"1"_s);
        QCOMPARE(looks.at(6).block, LineLook::Rule);
        QCOMPARE(styled(u"[^1]: The note."_s, looks.at(8), LineLook::Superscript), u"1"_s);
    }

    void unicodeColumns()
    {
        const QString line{u"ção 😀 **negrito**"_s};
        const LineLook look{markdown::lookLines(line).at(0)};
        QCOMPARE(styled(line, look, LineLook::Bold), u"negrito"_s);
    }

    void wrapping()
    {
        const QString text{u"one two"_s};
        const editing::Result bold{editing::wrap(text, 1, 1, u"**"_s)};
        QCOMPARE(applied(text, bold), u"**one** two"_s);
        QCOMPARE(bold.selectStart, 2);
        QCOMPARE(bold.selectEnd, 5);
        const QString wrapped{applied(text, bold)};
        QCOMPARE(applied(wrapped, editing::wrap(wrapped, 2, 5, u"**"_s)), text);
        QCOMPARE(applied(wrapped, editing::wrap(wrapped, 0, 7, u"**"_s)), text);
    }

    void tightListItemsHideTheirSyntax()
    {
        const QString line{u"- [ ] **a** and $x^2$"_s};
        const LineLook look{markdown::lookLines(line).at(0)};
        QCOMPARE(styled(line, look, LineLook::Bold), u"a"_s);
        QCOMPARE(styled(line, look, LineLook::Math), u"x^2"_s);
        QCOMPARE(styled(line, look, LineLook::Hidden), u"****$$"_s);
    }

    void tableDelimiterRowCollapses()
    {
        const QList<LineLook> looks{markdown::lookLines(u"| a | b |\n| - | - |\n| 1 | 2 |\n"_s)};
        QVERIFY((looks.at(1).block & LineLook::Collapsed) != 0U);
        QVERIFY((looks.at(2).block & LineLook::Collapsed) == 0U);
    }

    void htmlTags()
    {
        const QString line{u"<kbd>K</kbd> <b>b</b> H<sub>2</sub>O, <a href=\"https://x.org\">a link</a>."_s};
        const LineLook look{markdown::lookLines(line).at(0)};
        QCOMPARE(styled(line, look, LineLook::Key), u"K"_s);
        QCOMPARE(styled(line, look, LineLook::Bold), u"b"_s);
        QCOMPARE(styled(line, look, LineLook::Subscript), u"2"_s);
        QCOMPARE(styled(line, look, LineLook::Link), u"a link"_s);
        QCOMPARE(look.targets.size(), 1);
        QCOMPARE(look.targets.at(0).target, u"https://x.org"_s);
        QCOMPARE(
            styled(line, look, LineLook::Hidden),
            u"<kbd></kbd><b></b><sub></sub><a href=\"https://x.org\"></a>"_s
        );
    }

    void images()
    {
        const QTemporaryDir folder;
        QFile file{folder.filePath(u"i.png"_s)};
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.close();
        const QUrl base{QUrl::fromLocalFile(folder.filePath(u"doc.md"_s))};
        const QString text{
            u"<p align=\"center\"><img src=\"i.png\" width=\"128\"></p>\n\n![alt](i.png)\n\n![](missing.png)\n"_s
        };
        const QList<LineLook> looks{markdown::lookLines(text, base)};
        QCOMPARE(looks.at(0).images.size(), 1);
        QCOMPARE(looks.at(0).images.at(0).source, QUrl::fromLocalFile(file.fileName()).toString());
        QCOMPARE(looks.at(0).images.at(0).width, 128);
        QVERIFY((looks.at(0).block & LineLook::Centered) != 0U);
        QCOMPARE(looks.at(2).images.size(), 1);
        QCOMPARE(styled(u"![alt](i.png)"_s, looks.at(2), LineLook::Hidden), u"![alt](i.png)"_s);
        QVERIFY(looks.at(4).images.isEmpty());
        const QList<LineLook> div{
            markdown::lookLines(u"<div align=\"center\">\n  <img src=\"i.png\"> <img src=\"i.png\">\n</div>\n"_s, base)
        };
        QCOMPARE(div.at(1).images.size(), 2);
        QVERIFY((div.at(1).block & LineLook::Centered) != 0U);
        QCOMPARE(styled(u"![](missing.png)"_s, looks.at(4), LineLook::Faint), u"![](missing.png)"_s);
    }

    void drawings()
    {
        const QString text{
            u"a $x$ b\n\n$$\n\\frac{1}{2}\n$$\n\n$$y^2$$\n\ntext $$z$$\n\n```mermaid\nflowchart LR\n  A --> B\n```\n\n"
            "```math\nE = mc^2\n```\n\n```cpp\nint a;\n```\n"_s
        };
        const markdown::Parsed parsed{markdown::parse(text)};
        using markdown::DrawingKind;
        // Inline math and $$ beside text stay text; a plain fence is code.
        QCOMPARE(parsed.drawings.size(), 4);
        QCOMPARE(
            parsed.drawings.at(0),
            (markdown::Drawing{
                .code = u"\\frac{1}{2}"_s,
                .first = 2,
                .last = 4,
                .from = 0,
                .to = 2,
                .kind = DrawingKind::Math
            })
        );
        QCOMPARE(
            parsed.drawings.at(1),
            (markdown::Drawing{.code = u"y^2"_s, .first = 6, .last = 6, .from = 0, .to = 7, .kind = DrawingKind::Math})
        );
        QCOMPARE(
            parsed.drawings.at(2),
            (markdown::Drawing{
                .code = u"flowchart LR\n  A --> B\n"_s,
                .first = 10,
                .last = 13,
                .from = 0,
                .to = 3,
                .kind = DrawingKind::Diagram
            })
        );
        QCOMPARE(parsed.drawings.at(3).code, u"E = mc^2\n"_s);
        QCOMPARE(parsed.drawings.at(3).kind, DrawingKind::Math);
        QCOMPARE(parsed.looks, markdown::lookLines(text));
    }

    void drawingsShownInPlace()
    {
        const QString text{u"```mermaid\nflowchart LR\n  A --> B\n```\nafter\n"_s};
        const markdown::Parsed parsed{markdown::parse(text)};
        QCOMPARE(parsed.drawings.size(), 1);
        QList<LineLook> looks{parsed.looks};
        markdown::showDrawing(looks, parsed.drawings.at(0), u"file:///d.png"_s, 200, 80);
        QCOMPARE(looks.at(0).block, LineLook::CodeBlock | LineLook::Collapsed);
        QCOMPARE(looks.at(1).block, LineLook::CodeBlock | LineLook::Collapsed | LineLook::Joined);
        QCOMPARE(looks.at(2).block, LineLook::CodeBlock | LineLook::Collapsed | LineLook::Joined);
        // The closing fence holds the image, its text hidden.
        QCOMPARE(looks.at(3).block, LineLook::Joined);
        QCOMPARE(styled(u"```"_s, looks.at(3), LineLook::Hidden), u"```"_s);
        QCOMPARE(looks.at(3).images.size(), 1);
        QCOMPARE(
            looks.at(3).images.at(0),
            (LineLook::Image{.source = u"file:///d.png"_s, .start = 0, .length = 0, .width = 200, .height = 80})
        );
        QCOMPARE(looks.at(4), parsed.looks.at(4));
    }

    void lines()
    {
        const QString text{u"a\nb\n"_s};
        QCOMPARE(applied(text, editing::heading(text, 0, 0, 2)), u"## a\nb\n"_s);
        QCOMPARE(applied(u"## a"_s, editing::heading(u"## a"_s, 0, 0, 0)), u"a"_s);
        QCOMPARE(applied(text, editing::quote(text, 0, 3)), u"> a\n> b\n"_s);
        QCOMPARE(applied(u"> a\n> b"_s, editing::quote(u"> a\n> b"_s, 0, 7)), u"a\nb"_s);
        QCOMPARE(applied(text, editing::list(text, 0, 3, u"number"_s)), u"1. a\n2. b\n"_s);
        QCOMPARE(applied(u"- a\n- b"_s, editing::list(u"- a\n- b"_s, 0, 7, u"task"_s)), u"- [ ] a\n- [ ] b"_s);
        QCOMPARE(applied(u"- a\n- b"_s, editing::list(u"- a\n- b"_s, 0, 7, u"bullet"_s)), u"a\nb"_s);
    }

    void blocks()
    {
        const QString text{u"text"_s};
        QCOMPARE(applied(text, editing::rule(text, 4, 4)), u"text\n\n---"_s);
        const editing::Result table{editing::table(u""_s, 0, 0, 1, 2)};
        QCOMPARE(applied(u""_s, table), u"| Column 1 | Column 2 |\n| --- | --- |\n|  |  |"_s);
        QCOMPARE(table.selectStart, 2);
        QCOMPARE(applied(text, editing::link(text, 0, 4, false)), u"[text](url)"_s);
        QCOMPARE(applied(text, editing::image(text, 4, 4, u"a b/c.png"_s)), u"text![c](a%20b/c.png)"_s);
        QCOMPARE(applied(text, editing::image(text, 0, 4, u"c.png"_s)), u"![text](c.png)"_s);
        QCOMPARE(applied(text, editing::footnote(text, 4, 4)), u"text[^1]\n\n[^1]: "_s);
        QCOMPARE(applied(text, editing::codeBlock(text, 0, 4)), u"```\ntext\n```"_s);
    }

    // QTextDocument's importer takes the text after a tag left open as HTML: a '<' that opens none escaped.
    void importableKeepsOnlyHtmlThatCloses()
    {
        using markdown::importable;
        QCOMPARE(importable(u"Plain text, a > b."_s), u"Plain text, a > b."_s);
        QCOMPARE(importable(u"a < b and b > c"_s), u"a < b and b > c"_s);
        QCOMPARE(
            importable(u"std::vector<int> and Vec<T>, then more."_s),
            u"std::vector&lt;int> and Vec&lt;T>, then more."_s
        );
        QCOMPARE(importable(u"Use <file> and </end>."_s), u"Use &lt;file> and &lt;/end>."_s);
        // An element's tag left open: text too.
        QCOMPARE(importable(u"The <div> element."_s), u"The &lt;div> element."_s);
        // HTML that closes: shown.
        QCOMPARE(
            importable(u"<b>bold</b> and <span style=\"color:red\">red</span>"_s),
            u"<b>bold</b> and <span style=\"color:red\">red</span>"_s
        );
        QCOMPARE(importable(u"<div>\n<p>One</p>\n</div>"_s), u"<div>\n<p>One</p>\n</div>"_s);
        // Void elements closed, as the importer counts them.
        QCOMPARE(importable(u"one<br>two<br/><img src=\"a.png\">"_s), u"one<br/>two<br/><img src=\"a.png\"/>"_s);
        // Inside a closed pair, one left open stays text.
        QCOMPARE(importable(u"<b>x <i> y</b>"_s), u"<b>x &lt;i> y</b>"_s);
        // Links and comments as they are.
        QCOMPARE(
            importable(u"See <https://qt.io> or <a@b.org>. <!-- note -->"_s),
            u"See <https://qt.io> or <a@b.org>. <!-- note -->"_s
        );
        QCOMPARE(importable(u"<std::vector>"_s), u"&lt;std::vector>"_s);
        // Code as written.
        QCOMPARE(importable(u"`Vec<T>` and ``a <b> `c` ``, Vec<T>"_s), u"`Vec<T>` and ``a <b> `c` ``, Vec&lt;T>"_s);
        QCOMPARE(
            importable(u"```cpp\nstd::vector<int> v;\n```\nVec<T>\n~~~~\n<T>\n~~~~"_s),
            u"```cpp\nstd::vector<int> v;\n```\nVec&lt;T>\n~~~~\n<T>\n~~~~"_s
        );
    }
};

QTEST_GUILESS_MAIN(TestMarkdown)

#include "tst_markdown.moc"
