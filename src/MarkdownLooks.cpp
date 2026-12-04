#include "MarkdownLooks.h"

#include <md4c.h>

#include <QByteArray>
#include <QFileInfo>
#include <QRegularExpression>

#include <algorithm>
#include <array>
#include <ranges>

using namespace Qt::StringLiterals;

namespace kode::plugins::markdown
{

namespace
{

using Look = sdk::LineLook;

constexpr unsigned parserFlags{
    MD_FLAG_TABLES | MD_FLAG_STRIKETHROUGH | MD_FLAG_TASKLISTS | MD_FLAG_LATEXMATHSPANS | MD_FLAG_WIKILINKS |
    MD_FLAG_PERMISSIVEURLAUTOLINKS | MD_FLAG_PERMISSIVEWWWAUTOLINKS | MD_FLAG_PERMISSIVEEMAILAUTOLINKS |
    MD_FLAG_SUPERSCRIPTS | MD_FLAG_SUBSCRIPTS | MD_FLAG_ADMONITIONS | MD_FLAG_FOOTNOTES | MD_FLAG_HIGHLIGHT
};

// What decided a character's style.
enum class Role : quint8 {
    // Syntax where the line hides it (else plain).
    None,
    // Text md4c reported.
    Content,
    // Set here (a list's mark, a table's edge).
    Fixed,
};

namespace lineFlags
{
inline constexpr quint32 Attributed{1U};
// Its characters md4c did not report are syntax: hidden.
inline constexpr quint32 HidesSyntax{2U};
inline constexpr quint32 FrontMatter{4U};
} // namespace lineFlags

struct Container {
    // A task's mark ([x]'s x), else -1.
    qint32 taskMark{-1};
    qint32 bulletLevel{0};
    bool quote{false};
    bool ordered{false};
    bool firstLine{true};
};

// An HTML element open in the text: its name and style.
struct HtmlSpan {
    QString name;
    quint32 style{0};
    bool centered{false};
};

struct HtmlTag {
    QString name;
    QString attributes;
    bool closing{false};
};

bool isVoidElement(QStringView name)
{
    static constexpr std::array voids{u"img", u"br", u"hr", u"source", u"input", u"meta", u"link", u"wbr", u"col"};
    return std::ranges::any_of(voids, [name](QStringView candidate) { return name == candidate; });
}

quint32 htmlStyle(QStringView name)
{
    static constexpr std::array<std::pair<QStringView, quint32>, 18> styles{{
        {u"b", Look::Bold},
        {u"strong", Look::Bold},
        {u"h1", Look::Bold},
        {u"h2", Look::Bold},
        {u"h3", Look::Bold},
        {u"h4", Look::Bold},
        {u"h5", Look::Bold},
        {u"h6", Look::Bold},
        {u"i", Look::Italic},
        {u"em", Look::Italic},
        {u"u", Look::Underline},
        {u"ins", Look::Underline},
        {u"s", Look::Strikethrough},
        {u"del", Look::Strikethrough},
        {u"code", Look::Code},
        {u"kbd", Look::Key},
        {u"mark", Look::Highlight},
        {u"sup", Look::Superscript},
    }};
    if (name == u"sub") {
        return Look::Subscript;
    }
    if (name == u"a") {
        return Look::Link;
    }
    const auto found{std::ranges::find_if(styles, [name](const auto &entry) { return entry.first == name; })};
    return found != styles.end() ? found->second : 0U;
}

// An attribute's value in a tag's attributes ("" when missing).
QString htmlAttribute(const QString &attributes, QStringView name)
{
    static const QRegularExpression pattern{uR"re(([A-Za-z_:][-\w:.]*)\s*=\s*(?:"([^"]*)"|'([^']*)'|([^\s"'>]+)))re"_s};
    for (const QRegularExpressionMatch &match : pattern.globalMatch(attributes)) {
        if (match.capturedView(1).compare(name, Qt::CaseInsensitive) == 0) {
            for (const qint32 group : {2, 3, 4}) {
                if (match.capturedStart(group) >= 0) {
                    return match.captured(group);
                }
            }
        }
    }
    return {};
}

HtmlTag parseTag(QStringView tag)
{
    // tag: from '<' to '>' (excluded).
    HtmlTag parsed{};
    qsizetype at{1};
    if (at < tag.size() && tag.at(at) == u'/') {
        parsed.closing = true;
        ++at;
    }
    const qsizetype nameStart{at};
    while (at < tag.size() && (tag.at(at).isLetterOrNumber() || tag.at(at) == u'-')) {
        ++at;
    }
    parsed.name = tag.sliced(nameStart, at - nameStart).toString().toLower();
    parsed.attributes = tag.sliced(at).toString();
    return parsed;
}

qint32 pixels(const QString &value)
{
    bool ok{false};
    const qint32 number{value.trimmed().remove("px"_L1).toInt(&ok)};
    return ok && number > 0 ? number : 0;
}

struct LinkSpan {
    QString target;
    qint32 first{-1};
    qint32 last{-1};
};

QString string(const MD_ATTRIBUTE &value)
{
    return QString::fromUtf8(value.text, static_cast<qsizetype>(value.size));
}

QString linkTarget(QString target)
{
    if (target.startsWith("www."_L1)) {
        target.prepend("https://"_L1);
    }
    return target;
}

bool isBlank(QStringView text)
{
    return std::ranges::all_of(text, [](QChar c) { return c.isSpace() || c == u'>'; });
}

// A line's text without its quotes' marks and indentation.
QStringView unquoted(QStringView text)
{
    const auto start{std::ranges::find_if(text, [](QChar c) { return !c.isSpace() && c != u'>'; })};
    return text.sliced(start - text.begin());
}

quint32 spanStyle(MD_SPANTYPE type)
{
    switch (type) {
    case MD_SPAN_EM:
        return Look::Italic;
    case MD_SPAN_STRONG:
        return Look::Bold;
    case MD_SPAN_A:
    case MD_SPAN_WIKILINK:
        return Look::Link;
    case MD_SPAN_IMG:
        return Look::Link | Look::Italic;
    case MD_SPAN_CODE:
        return Look::Code;
    case MD_SPAN_DEL:
        return Look::Strikethrough;
    case MD_SPAN_LATEXMATH:
    case MD_SPAN_LATEXMATH_DISPLAY:
        return Look::Math;
    case MD_SPAN_U:
    case MD_SPAN_INS:
        return Look::Underline;
    case MD_SPAN_SUPERSCRIPT:
    case MD_SPAN_FOOTNOTE_REF:
        return Look::Superscript;
    case MD_SPAN_SUBSCRIPT:
        return Look::Subscript;
    case MD_SPAN_MARK:
        return Look::Highlight;
    case MD_SPAN_SPOILER:
        return 0U;
    }
    return 0U;
}

class Builder
{
public:
    Builder(const QString &text, const QUrl &base);

    Parsed build();

    int enterBlock(MD_BLOCKTYPE type, const void *detail);
    int leaveBlock(MD_BLOCKTYPE type);
    int enterSpan(MD_SPANTYPE type, const void *detail);
    int leaveSpan(MD_SPANTYPE type);
    int text(MD_TEXTTYPE type, const MD_CHAR *data, MD_SIZE size);

private:
    [[nodiscard]] qint32 lineOf(qint32 position) const;
    [[nodiscard]] qint32 lineEnd(qint32 line) const;
    [[nodiscard]] QStringView lineText(qint32 line) const;
    // The line's text after its containers' marks.
    [[nodiscard]] QStringView body(qint32 line) const;
    [[nodiscard]] qint32 position(const MD_CHAR *data) const;
    // The first line from the cursor with text: where a block without text starts.
    [[nodiscard]] qint32 nextLine() const;
    [[nodiscard]] quint32 finalStyle(qint32 line, qint32 position) const;

    void frontMatter();
    void cover(qint32 start, qint32 end, quint32 style);
    void fix(qint32 start, qint32 end, quint32 style);
    void attribute(qint32 line);
    void markItem(qint32 line, Container &item, qint32 &at);
    void scanContainers(qint32 line);
    void enterLeaf(MD_BLOCKTYPE type);
    void enterCode(const MD_BLOCK_CODE_DETAIL &detail);
    void leaveCode();
    void leaveHeading();
    void enterTable(const MD_BLOCK_TABLE_DETAIL &detail);
    void leaveTable();
    void padTable();
    void markAdmonition();
    void coverLabel(const MD_ATTRIBUTE &label);
    void leaveLink();
    void leaveDisplayMath();
    // The text from `from` to `to` is blank.
    [[nodiscard]] bool blankBetween(qint32 from, qint32 to) const;
    // An image's file URL ("" when it is not a local file that exists).
    [[nodiscard]] QString imageSource(const QString &source) const;
    void addImage(qint32 at, const QString &source, qint32 width, qint32 height);
    void html(qint32 start, qint32 end);
    void htmlTag(qint32 start, QStringView tag);
    [[nodiscard]] quint32 currentStyle(MD_TEXTTYPE type) const;
    void strayLines();
    [[nodiscard]] QList<Look> looks();

    QString m_text;
    QUrl m_base;
    QByteArray m_utf8;
    // Each byte's character, in UTF-16 positions.
    QList<qint32> m_positions;
    QList<qint32> m_lineStarts;
    QList<quint32> m_styles;
    QList<Role> m_roles;
    QList<Look> m_looks;
    QList<qint32> m_prefixes;
    QList<quint32> m_lineFlags;
    QList<Container> m_containers;
    QList<bool> m_lists;
    QList<quint32> m_spans;
    QList<LinkSpan> m_links;
    QList<HtmlSpan> m_html;
    QList<Drawing> m_drawings;
    // A drawing's code, as md4c reports it.
    QString m_drawn;
    qint32 m_cursor{0};
    qint32 m_mathFirst{-1};
    qint32 m_mathLast{-1};
    qint32 m_leafFirst{-1};
    qint32 m_leafLast{-1};
    qint32 m_fenceLine{-1};
    qint32 m_tableFirst{-1};
    qint32 m_tableLast{-1};
    qint32 m_heading{0};
    qint32 m_bulletDepth{0};
    MD_BLOCKTYPE m_leaf{MD_BLOCK_DOC};
    QChar m_fence;
    // The fence's drawing (```math, ```mermaid), else none.
    std::optional<DrawingKind> m_fenceDrawing;
    bool m_inMath{false};
};

Builder::Builder(const QString &text, const QUrl &base) : m_text{text}, m_base{base}, m_utf8{text.toUtf8()}
{
    m_positions.resize(m_utf8.size() + 1);
    qint32 position{0};
    for (qsizetype i{0}; i < m_utf8.size(); ++i) {
        const auto byte{static_cast<quint8>(m_utf8.at(i))};
        if ((byte & 0xC0U) == 0x80U) {
            m_positions[i] = m_positions[i - 1];
            continue;
        }
        m_positions[i] = position;
        position += byte >= 0xF0U ? 2 : 1;
    }
    m_positions[m_utf8.size()] = static_cast<qint32>(text.size());
    m_lineStarts.emplace_back(0);
    for (qsizetype i{0}; i < text.size(); ++i) {
        if (text.at(i) == u'\n') {
            m_lineStarts.emplace_back(static_cast<qint32>(i + 1));
        }
    }
    const auto lines{m_lineStarts.size()};
    m_styles.resize(text.size());
    m_roles.resize(text.size(), Role::None);
    m_looks.resize(lines);
    m_prefixes.resize(lines);
    m_lineFlags.resize(lines);
}

qint32 Builder::lineOf(qint32 position) const
{
    return static_cast<qint32>(std::ranges::upper_bound(m_lineStarts, position) - m_lineStarts.begin()) - 1;
}

qint32 Builder::lineEnd(qint32 line) const
{
    return line + 1 < m_lineStarts.size() ? m_lineStarts.at(line + 1) - 1 : static_cast<qint32>(m_text.size());
}

QStringView Builder::lineText(qint32 line) const
{
    const qint32 start{m_lineStarts.at(line)};
    return QStringView{m_text}.sliced(start, lineEnd(line) - start);
}

QStringView Builder::body(qint32 line) const
{
    return lineText(line).sliced(m_prefixes.at(line));
}

qint32 Builder::position(const MD_CHAR *data) const
{
    const qsizetype offset{data - m_utf8.constData()};
    return offset >= 0 && offset <= m_utf8.size() ? m_positions.at(offset) : -1;
}

qint32 Builder::nextLine() const
{
    auto line{m_cursor};
    while (line < m_lineStarts.size() && isBlank(lineText(line))) {
        ++line;
    }
    return std::min(line, static_cast<qint32>(m_lineStarts.size() - 1));
}

void Builder::cover(qint32 start, qint32 end, quint32 style)
{
    std::ranges::fill(m_roles.begin() + start, m_roles.begin() + end, Role::Content);
    std::ranges::fill(m_styles.begin() + start, m_styles.begin() + end, style);
}

void Builder::fix(qint32 start, qint32 end, quint32 style)
{
    std::ranges::fill(m_roles.begin() + start, m_roles.begin() + end, Role::Fixed);
    std::ranges::fill(m_styles.begin() + start, m_styles.begin() + end, style);
}

// YAML (---) or TOML (+++) at the very top: faint, and blank for md4c.
void Builder::frontMatter()
{
    const QStringView fence{m_text.startsWith("---\n"_L1) ? u"---" : m_text.startsWith("+++\n"_L1) ? u"+++" : u""};
    if (fence.isEmpty()) {
        return;
    }
    qint32 last{1};
    while (last < m_lineStarts.size() && lineText(last) != fence && !(fence == u"---" && lineText(last) == u"...")) {
        ++last;
    }
    if (last >= m_lineStarts.size()) {
        return;
    }
    const qint32 endByte{static_cast<qint32>(
        std::ranges::lower_bound(m_positions, m_lineStarts.at(last) + static_cast<qint32>(fence.size())) -
        m_positions.begin()
    )};
    std::ranges::replace_if(m_utf8.begin(), m_utf8.begin() + endByte, [](char c) { return c != '\n'; }, ' ');
    for (qint32 line{0}; line <= last; ++line) {
        m_lineFlags[line] |= lineFlags::Attributed | lineFlags::FrontMatter;
        fix(m_lineStarts.at(line), lineEnd(line), Look::Faint);
    }
    m_cursor = last + 1;
}

void Builder::markItem(qint32 line, Container &item, qint32 &at)
{
    const QStringView text{lineText(line)};
    const qint32 start{m_lineStarts.at(line)};
    while (at < text.size() && text.at(at).isSpace()) {
        ++at;
    }
    if (!item.firstLine || at >= text.size()) {
        return;
    }
    item.firstLine = false;
    if (item.ordered) {
        while (at < text.size() && text.at(at).isDigit()) {
            ++at;
        }
        at = std::min(at + 1, static_cast<qint32>(text.size()));
    } else {
        fix(start + at, start + at + 1, Look::Concealed);
        if (item.taskMark < 0) {
            m_looks[line].marks.emplace_back(Look::Mark{
                .replacement = {},
                .kind = Look::Mark::Bullet,
                .start = at,
                .length = 1,
                .level = item.bulletLevel % 2
            });
        }
        ++at;
    }
    while (at < text.size() && text.at(at).isSpace()) {
        ++at;
    }
    const qint32 mark{item.taskMark - start};
    if (item.taskMark < 0 || mark < 1 || mark + 1 >= text.size()) {
        return;
    }
    const bool done{text.at(mark) != u' '};
    fix(start + mark - 1, start + mark + 2, Look::Concealed);
    m_looks[line].marks.emplace_back(Look::Mark{
        .replacement = done ? u"[ ]"_s : u"[x]"_s,
        .kind = done ? Look::Mark::DoneTask : Look::Mark::Task,
        .start = mark - 1,
        .length = 3,
        .level = 0
    });
    // Its text starts after the space past the box (shown).
    at = std::max(at, mark + 2);
    while (at < text.size() && text.at(at).isSpace()) {
        ++at;
    }
}

// Its quotes' bars and its list item's bullet or checkbox, up to where its text starts.
void Builder::scanContainers(qint32 line)
{
    const QStringView text{lineText(line)};
    const qint32 start{m_lineStarts.at(line)};
    qint32 at{0};
    for (Container &container : m_containers) {
        if (!container.quote) {
            markItem(line, container, at);
            continue;
        }
        qint32 spaces{0};
        while (at < text.size() && text.at(at) == u' ' && spaces < 3) {
            ++at;
            ++spaces;
        }
        if (at >= text.size() || text.at(at) != u'>') {
            break;
        }
        fix(start + at, start + at + 1, Look::Concealed);
        m_looks[line].marks.emplace_back(
            Look::Mark{.replacement = {}, .kind = Look::Mark::QuoteBar, .start = at, .length = 1, .level = 0}
        );
        ++at;
        if (at < text.size() && text.at(at) == u' ') {
            ++at;
        }
    }
    m_prefixes[line] = std::min(at, static_cast<qint32>(text.size()));
}

void Builder::attribute(qint32 line)
{
    m_leafFirst = m_leafFirst < 0 ? line : std::min(m_leafFirst, line);
    m_leafLast = std::max(m_leafLast, line);
    m_cursor = std::max(m_cursor, line + 1);
    if ((m_lineFlags.at(line) & lineFlags::Attributed) != 0U) {
        return;
    }
    m_lineFlags[line] |= lineFlags::Attributed;
    scanContainers(line);
    Look &look{m_looks[line]};
    switch (m_leaf) {
    case MD_BLOCK_H:
        look.heading = m_heading;
        m_lineFlags[line] |= lineFlags::HidesSyntax;
        break;
    case MD_BLOCK_P:
        m_lineFlags[line] |= lineFlags::HidesSyntax;
        break;
    case MD_BLOCK_TABLE:
        look.block |= Look::TableRow;
        m_lineFlags[line] |= lineFlags::HidesSyntax;
        break;
    case MD_BLOCK_CODE:
        look.block |= Look::CodeBlock;
        break;
    case MD_BLOCK_DOC:
        // A tight list's item: its text without a paragraph.
        if (!m_containers.isEmpty() && !m_containers.last().quote) {
            m_lineFlags[line] |= lineFlags::HidesSyntax;
        }
        break;
    default:
        break;
    }
}

void Builder::enterLeaf(MD_BLOCKTYPE type)
{
    m_leaf = type;
    m_leafFirst = -1;
    m_leafLast = -1;
}

void Builder::enterCode(const MD_BLOCK_CODE_DETAIL &detail)
{
    enterLeaf(MD_BLOCK_CODE);
    m_fenceLine = -1;
    m_fenceDrawing.reset();
    m_drawn.clear();
    if (detail.fence_char == 0) {
        return;
    }
    if (const QString language{string(detail.lang).toLower()}; language == "mermaid"_L1) {
        m_fenceDrawing = DrawingKind::Diagram;
    } else if (language == "math"_L1) {
        m_fenceDrawing = DrawingKind::Math;
    }
    m_fence = QChar{static_cast<char16_t>(detail.fence_char)};
    m_fenceLine = nextLine();
    attribute(m_fenceLine);
    fix(m_lineStarts.at(m_fenceLine) + m_prefixes.at(m_fenceLine), lineEnd(m_fenceLine), Look::Faint);
}

void Builder::leaveCode()
{
    if (m_leafFirst < 0) {
        return;
    }
    const qint32 last{m_leafLast};
    for (qint32 line{m_leafFirst}; line < last; ++line) {
        attribute(line);
    }
    if (m_fenceLine < 0) {
        return;
    }
    qint32 close{last + 1};
    while (close < m_lineStarts.size() && isBlank(lineText(close))) {
        ++close;
    }
    const QString closing{3, m_fence};
    if (close >= m_lineStarts.size() || !unquoted(lineText(close)).startsWith(closing)) {
        return;
    }
    for (qint32 line{last + 1}; line <= close; ++line) {
        attribute(line);
    }
    fix(m_lineStarts.at(close) + m_prefixes.at(close), lineEnd(close), Look::Faint);
    if (m_fenceDrawing && !m_drawn.trimmed().isEmpty()) {
        m_drawings.emplace_back(Drawing{
            .code = m_drawn,
            .first = m_fenceLine,
            .last = close,
            .from = m_prefixes.at(close),
            .to = lineEnd(close) - m_lineStarts.at(close),
            .kind = *m_fenceDrawing,
        });
    }
}

bool Builder::blankBetween(qint32 from, qint32 to) const
{
    return from >= to || QStringView{m_text}.sliced(from, to - from).trimmed().isEmpty();
}

// `$$…$$` alone on its lines: a drawing.
void Builder::leaveDisplayMath()
{
    m_inMath = false;
    if (m_mathFirst < 0 || m_drawn.trimmed().isEmpty()) {
        return;
    }
    // Its delimiters, past the line breaks around its text.
    qint32 open{m_mathFirst};
    while (open > 0 && m_text.at(open - 1).isSpace()) {
        --open;
    }
    open -= 2;
    qint32 close{m_mathLast};
    while (close < m_text.size() && m_text.at(close).isSpace()) {
        ++close;
    }
    close += 2;
    if (open < 0 || close > m_text.size() || QStringView{m_text}.sliced(open, 2) != u"$$" ||
        QStringView{m_text}.sliced(close - 2, 2) != u"$$") {
        return;
    }
    const qint32 first{lineOf(open)};
    const qint32 last{lineOf(close - 1)};
    for (qint32 line{first}; line <= last; ++line) {
        attribute(line);
    }
    if (!blankBetween(m_lineStarts.at(first) + m_prefixes.at(first), open) || !blankBetween(close, lineEnd(last))) {
        return;
    }
    m_drawings.emplace_back(Drawing{
        .code = m_drawn.trimmed(),
        .first = first,
        .last = last,
        .from = m_prefixes.at(last),
        .to = lineEnd(last) - m_lineStarts.at(last),
        .kind = DrawingKind::Math,
    });
}

// A Setext heading's underline (=== or ---): hidden.
void Builder::leaveHeading()
{
    if (m_leafFirst < 0 || body(m_leafFirst).trimmed().startsWith(u'#')) {
        return;
    }
    const qint32 underline{m_leafLast + 1};
    if (underline >= m_lineStarts.size()) {
        return;
    }
    const QStringView rule{unquoted(lineText(underline)).trimmed()};
    const bool setext{
        !rule.isEmpty() && (std::ranges::all_of(rule, [](QChar c) { return c == u'='; }) ||
                            std::ranges::all_of(rule, [](QChar c) { return c == u'-'; }))
    };
    if (!setext) {
        return;
    }
    attribute(underline);
    m_looks[underline].heading = 0;
}

void Builder::enterTable(const MD_BLOCK_TABLE_DETAIL &detail)
{
    enterLeaf(MD_BLOCK_TABLE);
    m_tableFirst = nextLine();
    m_tableLast = std::min(
        m_tableFirst + 1 + static_cast<qint32>(detail.body_row_count),
        static_cast<qint32>(m_lineStarts.size() - 1)
    );
    for (qint32 line{m_tableFirst}; line <= m_tableLast; ++line) {
        attribute(line);
    }
    m_looks[m_tableFirst].block |= Look::TableTop | Look::TableHeader;
    const qint32 rule{m_tableFirst + 1};
    if (rule <= m_tableLast) {
        fix(m_lineStarts.at(rule) + m_prefixes.at(rule), lineEnd(rule), Look::Concealed);
        m_looks[rule].block |= Look::Collapsed;
    }
}

void Builder::leaveTable()
{
    for (qint32 line{m_tableFirst}; line <= m_tableLast; ++line) {
        const qint32 start{m_lineStarts.at(line)};
        for (qint32 at{start + m_prefixes.at(line)}; at < lineEnd(line); ++at) {
            if (m_text.at(at) != u'|' || m_roles.at(at) == Role::Content) {
                continue;
            }
            fix(at, at + 1, Look::Concealed);
            m_looks[line].marks.emplace_back(Look::Mark{
                .replacement = {},
                .kind = Look::Mark::TableEdge,
                .start = at - start,
                .length = 1,
                .level = 0
            });
        }
    }
    padTable();
}

// Each column as wide as its widest cell: room after each cell's last character shown.
void Builder::padTable()
{
    struct Cell {
        qint32 line{0};
        qint32 column{0};
        // Where its room goes (in the line), -1: nowhere.
        qint32 padAt{-1};
        qint32 width{0};
    };
    QList<Cell> cells;
    QList<qint32> widths;
    for (qint32 line{m_tableFirst}; line <= m_tableLast; ++line) {
        const qint32 start{m_lineStarts.at(line)};
        QList<qint32> edges;
        for (const Look::Mark &mark : m_looks.at(line).marks) {
            if (mark.kind == Look::Mark::TableEdge) {
                edges.emplace_back(mark.start);
            }
        }
        edges.emplace_back(lineEnd(line) - start);
        qint32 from{m_prefixes.at(line)};
        for (const qint32 edge : edges) {
            if (edge <= from) {
                from = edge + 1;
                continue;
            }
            Cell cell{.line = line, .column = static_cast<qint32>(cells.size()), .padAt = from - 1, .width = 0};
            for (qint32 at{from}; at < edge; ++at) {
                if (finalStyle(line, start + at) != Look::Hidden) {
                    ++cell.width;
                    cell.padAt = at;
                }
            }
            cells.emplace_back(cell);
            from = edge + 1;
        }
    }
    qint32 previousLine{-1};
    qint32 column{0};
    for (Cell &cell : cells) {
        column = cell.line == previousLine ? column + 1 : 0;
        previousLine = cell.line;
        cell.column = column;
        widths.resize(std::max(widths.size(), static_cast<qsizetype>(column + 1)));
        widths[column] = std::max(widths.at(column), cell.width);
    }
    for (const Cell &cell : cells) {
        if (const qint32 room{widths.at(cell.column) - cell.width}; room > 0 && cell.padAt >= 0) {
            m_looks[cell.line].pads.emplace_back(Look::Pad{.column = cell.padAt, .columns = room});
        }
    }
}

// > [!NOTE]: the kind in bold, its brackets hidden.
void Builder::markAdmonition()
{
    const qint32 line{nextLine()};
    const MD_BLOCKTYPE leaf{m_leaf};
    m_leaf = MD_BLOCK_P;
    attribute(line);
    m_leaf = leaf;
    const qint32 start{m_lineStarts.at(line) + m_prefixes.at(line)};
    const qint32 end{lineEnd(line)};
    if (end - start < 4) {
        return;
    }
    fix(start, start + 2, Look::Hidden);
    fix(start + 2, end - 1, Look::Bold);
    fix(end - 1, end, Look::Hidden);
}

void Builder::coverLabel(const MD_ATTRIBUTE &label)
{
    const qint32 start{position(label.text)};
    const qint32 end{position(label.text + label.size)};
    if (start >= 0 && end > start) {
        fix(start, end, Look::Superscript);
    }
}

void Builder::leaveLink()
{
    const LinkSpan link{m_links.takeLast()};
    if (link.first < 0 || link.target.isEmpty()) {
        return;
    }
    for (qint32 line{lineOf(link.first)}; line <= lineOf(link.last - 1); ++line) {
        const qint32 start{std::max(link.first, m_lineStarts.at(line))};
        const qint32 end{std::min(link.last, lineEnd(line))};
        if (end > start) {
            m_looks[line].targets.emplace_back(
                Look::Target{.target = link.target, .start = start - m_lineStarts.at(line), .length = end - start}
            );
        }
    }
}

int Builder::enterBlock(MD_BLOCKTYPE type, const void *detail)
{
    switch (type) {
    case MD_BLOCK_QUOTE:
        m_containers.emplace_back(Container{.quote = true});
        break;
    case MD_BLOCK_ADMONITION:
        m_containers.emplace_back(Container{.quote = true});
        markAdmonition();
        break;
    case MD_BLOCK_UL:
    case MD_BLOCK_OL:
        m_lists.emplace_back(type == MD_BLOCK_OL);
        m_bulletDepth += type == MD_BLOCK_UL ? 1 : 0;
        break;
    case MD_BLOCK_LI: {
        const auto *const item{static_cast<const MD_BLOCK_LI_DETAIL *>(detail)};
        m_containers.emplace_back(Container{
            .taskMark = item->is_task != 0 ? m_positions.at(item->task_mark_offset) : -1,
            .bulletLevel = std::max(0, m_bulletDepth - 1),
            .ordered = !m_lists.isEmpty() && m_lists.last(),
        });
        break;
    }
    case MD_BLOCK_HR: {
        enterLeaf(MD_BLOCK_HR);
        const qint32 line{nextLine()};
        attribute(line);
        m_looks[line].block |= Look::Rule;
        fix(m_lineStarts.at(line) + m_prefixes.at(line), lineEnd(line), Look::Concealed);
        break;
    }
    case MD_BLOCK_H:
        enterLeaf(MD_BLOCK_H);
        m_heading = static_cast<qint32>(static_cast<const MD_BLOCK_H_DETAIL *>(detail)->level);
        break;
    case MD_BLOCK_CODE:
        enterCode(*static_cast<const MD_BLOCK_CODE_DETAIL *>(detail));
        break;
    case MD_BLOCK_HTML:
    case MD_BLOCK_P:
        enterLeaf(type);
        break;
    case MD_BLOCK_TABLE:
        enterTable(*static_cast<const MD_BLOCK_TABLE_DETAIL *>(detail));
        break;
    case MD_BLOCK_FOOTNOTE_DEF:
        coverLabel(static_cast<const MD_BLOCK_FOOTNOTE_DEF_DETAIL *>(detail)->label);
        break;
    default:
        break;
    }
    return 0;
}

int Builder::leaveBlock(MD_BLOCKTYPE type)
{
    switch (type) {
    case MD_BLOCK_QUOTE:
    case MD_BLOCK_ADMONITION:
    case MD_BLOCK_LI:
        if (!m_containers.isEmpty()) {
            m_containers.removeLast();
        }
        break;
    case MD_BLOCK_UL:
    case MD_BLOCK_OL:
        m_bulletDepth -= type == MD_BLOCK_UL ? 1 : 0;
        if (!m_lists.isEmpty()) {
            m_lists.removeLast();
        }
        break;
    case MD_BLOCK_H:
        leaveHeading();
        break;
    case MD_BLOCK_CODE:
        leaveCode();
        break;
    case MD_BLOCK_TABLE:
        leaveTable();
        break;
    default:
        break;
    }
    if (type == MD_BLOCK_H || type == MD_BLOCK_CODE || type == MD_BLOCK_TABLE || type == MD_BLOCK_P ||
        type == MD_BLOCK_HTML || type == MD_BLOCK_HR) {
        m_leaf = MD_BLOCK_DOC;
        m_html.clear();
    }
    return 0;
}

int Builder::enterSpan(MD_SPANTYPE type, const void *detail)
{
    m_spans.emplace_back(spanStyle(type));
    switch (type) {
    case MD_SPAN_LATEXMATH_DISPLAY:
        m_inMath = true;
        m_drawn.clear();
        m_mathFirst = -1;
        m_mathLast = -1;
        break;
    case MD_SPAN_A: {
        const auto *const link{static_cast<const MD_SPAN_A_DETAIL *>(detail)};
        m_links.emplace_back(LinkSpan{.target = linkTarget(string(link->href))});
        break;
    }
    case MD_SPAN_IMG: {
        const MD_ATTRIBUTE &src{static_cast<const MD_SPAN_IMG_DETAIL *>(detail)->src};
        const qint32 at{position(src.text)};
        const QString source{imageSource(string(src))};
        if (source.isEmpty() || at < 0) {
            // Not shown: its alternative text a link, its target faint.
            m_links.emplace_back(LinkSpan{.target = string(src)});
            if (const qint32 end{position(src.text + src.size)}; at >= 0 && end > at) {
                fix(at, end, Look::Faint);
            }
            break;
        }
        // Shown: its alternative text hidden.
        m_spans.last() = Look::Hidden;
        m_links.emplace_back(LinkSpan{});
        addImage(at, source, 0, 0);
        break;
    }
    case MD_SPAN_WIKILINK: {
        QString target{string(static_cast<const MD_SPAN_WIKILINK_DETAIL *>(detail)->target)};
        if (!target.contains(u'.')) {
            target += ".md"_L1;
        }
        m_links.emplace_back(LinkSpan{.target = std::move(target)});
        break;
    }
    case MD_SPAN_FOOTNOTE_REF:
        coverLabel(static_cast<const MD_SPAN_FOOTNOTE_REF_DETAIL *>(detail)->label);
        break;
    default:
        break;
    }
    return 0;
}

int Builder::leaveSpan(MD_SPANTYPE type)
{
    if (!m_spans.isEmpty()) {
        m_spans.removeLast();
    }
    if ((type == MD_SPAN_A || type == MD_SPAN_IMG || type == MD_SPAN_WIKILINK) && !m_links.isEmpty()) {
        leaveLink();
    }
    if (type == MD_SPAN_LATEXMATH_DISPLAY) {
        leaveDisplayMath();
    }
    return 0;
}

int Builder::text(MD_TEXTTYPE type, const MD_CHAR *data, MD_SIZE size)
{
    const qint32 start{position(data)};
    const qint32 end{position(data + size)};
    if (m_inMath || (m_fenceDrawing && m_leaf == MD_BLOCK_CODE)) {
        const bool lineBreak{type == MD_TEXT_BR || type == MD_TEXT_SOFTBR};
        m_drawn += lineBreak ? u"\n"_s : QString::fromUtf8(data, static_cast<qsizetype>(size));
        if (m_inMath && !lineBreak && start >= 0) {
            m_mathFirst = m_mathFirst < 0 ? start : m_mathFirst;
            m_mathLast = std::max(m_mathLast, end);
        }
    }
    if (start < 0 || end < start || type == MD_TEXT_BR || type == MD_TEXT_SOFTBR) {
        return 0;
    }
    const bool centered{std::ranges::any_of(m_html, &HtmlSpan::centered)};
    for (qint32 line{lineOf(start)}; line <= lineOf(std::max(start, end - 1)); ++line) {
        attribute(line);
        if (centered) {
            m_looks[line].block |= Look::Centered;
        }
    }
    if (type == MD_TEXT_HTML && m_leaf != MD_BLOCK_CODE) {
        html(start, end);
    } else {
        cover(start, end, currentStyle(type));
    }
    for (LinkSpan &link : m_links) {
        link.first = link.first < 0 ? start : std::min(link.first, start);
        link.last = std::max(link.last, end);
    }
    return 0;
}

quint32 Builder::currentStyle(MD_TEXTTYPE type) const
{
    if (m_leaf == MD_BLOCK_CODE || type == MD_TEXT_CODE) {
        return m_leaf == MD_BLOCK_CODE ? 0U : std::ranges::fold_left(m_spans, 0U, std::bit_or{});
    }
    const quint32 spans{std::ranges::fold_left(m_spans, 0U, std::bit_or{})};
    return std::ranges::fold_left(m_html, spans, [](quint32 style, const HtmlSpan &span) {
        return style | span.style;
    });
}

QString Builder::imageSource(const QString &source) const
{
    const QUrl url{m_base.resolved(QUrl{source})};
    return url.isLocalFile() && QFileInfo::exists(url.toLocalFile()) ? url.toString() : QString{};
}

void Builder::addImage(qint32 at, const QString &source, qint32 width, qint32 height)
{
    const qint32 line{lineOf(at)};
    m_looks[line].images.emplace_back(Look::Image{
        .source = source,
        .start = at - m_lineStarts.at(line),
        .length = 0,
        .width = width,
        .height = height
    });
}

// HTML's text: its tags hidden and applied, the text between them styled.
void Builder::html(qint32 start, qint32 end)
{
    qint32 at{start};
    while (at < end) {
        const auto open{m_text.indexOf(u'<', at)};
        const qint32 textEnd{open < 0 || open >= end ? end : static_cast<qint32>(open)};
        if (textEnd > at) {
            cover(at, textEnd, currentStyle(MD_TEXT_NORMAL));
        }
        if (textEnd >= end) {
            return;
        }
        const bool comment{QStringView{m_text}.sliced(textEnd).startsWith(u"<!--")};
        const auto close{comment ? m_text.indexOf("-->"_L1, textEnd) : m_text.indexOf(u'>', textEnd)};
        const qint32 tagEnd{close < 0 || close >= end ? end : static_cast<qint32>(close) + (comment ? 3 : 1)};
        cover(textEnd, tagEnd, Look::Hidden);
        if (!comment) {
            htmlTag(textEnd, QStringView{m_text}.sliced(textEnd, tagEnd - textEnd).chopped(1));
        }
        at = tagEnd;
    }
}

void Builder::htmlTag(qint32 start, QStringView tag)
{
    const HtmlTag parsed{parseTag(tag)};
    if (parsed.name.isEmpty()) {
        return;
    }
    if (parsed.closing) {
        const auto open{std::ranges::find(m_html | std::views::reverse, parsed.name, &HtmlSpan::name)};
        if (open == (m_html | std::views::reverse).end()) {
            return;
        }
        if (parsed.name == "a"_L1 && !m_links.isEmpty()) {
            leaveLink();
        }
        m_html.remove(std::distance(m_html.begin(), open.base()) - 1);
        return;
    }
    if (parsed.name == "img"_L1) {
        if (const QString source{imageSource(htmlAttribute(parsed.attributes, u"src"))}; !source.isEmpty()) {
            addImage(
                start,
                source,
                pixels(htmlAttribute(parsed.attributes, u"width")),
                pixels(htmlAttribute(parsed.attributes, u"height"))
            );
        }
        return;
    }
    if (isVoidElement(parsed.name) || parsed.attributes.trimmed().endsWith(u'/')) {
        return;
    }
    if (parsed.name == "a"_L1) {
        m_links.emplace_back(LinkSpan{.target = linkTarget(htmlAttribute(parsed.attributes, u"href"))});
    }
    const bool centered{
        parsed.name == "center"_L1 ||
        htmlAttribute(parsed.attributes, u"align").compare("center"_L1, Qt::CaseInsensitive) == 0
    };
    if (centered) {
        m_looks[lineOf(start)].block |= Look::Centered;
    }
    m_html.emplace_back(HtmlSpan{.name = parsed.name, .style = htmlStyle(parsed.name), .centered = centered});
}

quint32 Builder::finalStyle(qint32 line, qint32 position) const
{
    if (m_roles.at(position) != Role::None) {
        return m_styles.at(position);
    }
    const bool hides{(m_lineFlags.at(line) & lineFlags::HidesSyntax) != 0U};
    return hides && position - m_lineStarts.at(line) >= m_prefixes.at(line) ? Look::Hidden : 0U;
}

// Lines no block took: a link's definition, a quote's empty line.
void Builder::strayLines()
{
    for (qint32 line{0}; line < m_lineStarts.size(); ++line) {
        if ((m_lineFlags.at(line) & lineFlags::Attributed) != 0U || lineText(line).trimmed().isEmpty()) {
            continue;
        }
        const QStringView text{lineText(line)};
        const qint32 start{m_lineStarts.at(line)};
        qint32 at{0};
        for (; at < text.size() && (text.at(at).isSpace() || text.at(at) == u'>'); ++at) {
            if (text.at(at) == u'>') {
                fix(start + at, start + at + 1, Look::Concealed);
                m_looks[line].marks.emplace_back(
                    Look::Mark{.replacement = {}, .kind = Look::Mark::QuoteBar, .start = at, .length = 1, .level = 0}
                );
            }
        }
        fix(start + at, lineEnd(line), Look::Faint);
    }
}

QList<Look> Builder::looks()
{
    for (qint32 line{0}; line < m_lineStarts.size(); ++line) {
        Look &look{m_looks[line]};
        const qint32 start{m_lineStarts.at(line)};
        const qint32 end{lineEnd(line)};
        for (qint32 at{start}; at < end;) {
            const quint32 style{finalStyle(line, at)};
            qint32 next{at + 1};
            while (next < end && finalStyle(line, next) == style) {
                ++next;
            }
            if (style != 0U) {
                look.spans.emplace_back(Look::Span{.start = at - start, .length = next - at, .style = style});
            }
            at = next;
        }
    }
    return std::move(m_looks);
}

Parsed Builder::build()
{
    frontMatter();
    const MD_PARSER parser{
        .abi_version = 0,
        .flags = parserFlags,
        .enter_block = [](MD_BLOCKTYPE type, void *detail, void *self
                       ) { return static_cast<Builder *>(self)->enterBlock(type, detail); },
        .leave_block = [](MD_BLOCKTYPE type, void *, void *self
                       ) { return static_cast<Builder *>(self)->leaveBlock(type); },
        .enter_span = [](MD_SPANTYPE type, void *detail, void *self
                      ) { return static_cast<Builder *>(self)->enterSpan(type, detail); },
        .leave_span = [](MD_SPANTYPE type, void *, void *self
                      ) { return static_cast<Builder *>(self)->leaveSpan(type); },
        .text = [](MD_TEXTTYPE type, const MD_CHAR *data, MD_SIZE size, void *self
                ) { return static_cast<Builder *>(self)->text(type, data, size); },
        .debug_log = nullptr,
        .syntax = nullptr,
    };
    md_parse(m_utf8.constData(), static_cast<MD_SIZE>(m_utf8.size()), &parser, this);
    strayLines();
    return {.looks = looks(), .drawings = std::move(m_drawings)};
}

} // namespace

Parsed parse(const QString &text, const QUrl &base)
{
    return Builder{text, base}.build();
}

QList<sdk::LineLook> lookLines(const QString &text, const QUrl &base)
{
    return parse(text, base).looks;
}

void showDrawing(QList<sdk::LineLook> &looks, const Drawing &drawing, const QString &image, qint32 width, qint32 height)
{
    if (drawing.first < 0 || drawing.last >= looks.size() || drawing.first > drawing.last) {
        return;
    }
    for (qint32 line{drawing.first}; line < drawing.last; ++line) {
        looks[line].block |= Look::Collapsed;
    }
    for (qint32 line{drawing.first + 1}; line <= drawing.last; ++line) {
        looks[line].block |= Look::Joined;
    }
    Look &shown{looks[drawing.last]};
    shown.block &= ~Look::CodeBlock;
    shown.spans.removeIf([&drawing](const Look::Span &span) { return span.start + span.length > drawing.from; });
    if (drawing.to > drawing.from) {
        shown.spans.emplace_back(
            Look::Span{.start = drawing.from, .length = drawing.to - drawing.from, .style = Look::Hidden}
        );
    }
    shown.images.emplace_back(
        Look::Image{.source = image, .start = drawing.from, .length = 0, .width = width, .height = height}
    );
}

std::optional<std::pair<qsizetype, qsizetype>>
changedLines(const QList<sdk::LineLook> &before, const QList<sdk::LineLook> &after)
{
    const qsizetype first{std::ranges::mismatch(before, after).in2 - after.cbegin()};
    if (after.isEmpty() || (first == after.size() && before.size() == after.size())) {
        return std::nullopt;
    }
    // Alike from the end, without reaching back past `first` in either.
    const qsizetype room{std::min(before.size(), after.size()) - first};
    const auto beforeBack{before | std::views::reverse | std::views::take(room)};
    const auto afterBack{after | std::views::reverse | std::views::take(room)};
    const qsizetype alike{std::ranges::mismatch(beforeBack, afterBack).in2 - afterBack.begin()};
    const qsizetype last{std::max(first, after.size() - 1 - alike)};
    return std::pair{std::min(first, after.size() - 1), std::min(last, after.size() - 1)};
}

} // namespace kode::plugins::markdown
