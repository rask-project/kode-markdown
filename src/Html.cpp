#include "Html.h"

#include <QList>
#include <QRegularExpression>
#include <QSet>
#include <QStringView>

#include <algorithm>
#include <ranges>

using namespace Qt::StringLiterals;

namespace kode::plugins::markdown
{

namespace
{

// A stretch of the text, [start, end).
struct Range {
    qsizetype start{0};
    qsizetype end{0};
};

// A tag of a known element, kept once its end is found.
struct Tag {
    QString name;
    qsizetype start{0};
    qsizetype end{0};
    bool closing{false};
    bool selfClosing{false};
    bool kept{false};
};

// A change to the text: its '<' escaped, else a '/' put before its '>'.
struct Change {
    qsizetype at{0};
    bool escape{false};
};

// A fence's mark and length; length 0: no fence.
struct Fence {
    QChar mark;
    qsizetype length{0};
};

// The elements whose tags are shown as HTML; another name is text (`<T>`, `<int>`, `<path>`).
const QSet<QString> &knownElements()
{
    static const QSet<QString> elements{
        u"a"_s,       u"abbr"_s,    u"address"_s, u"article"_s, u"aside"_s, u"b"_s,      u"big"_s,      u"blockquote"_s,
        u"br"_s,      u"caption"_s, u"center"_s,  u"cite"_s,    u"code"_s,  u"col"_s,    u"colgroup"_s, u"dd"_s,
        u"del"_s,     u"details"_s, u"dfn"_s,     u"div"_s,     u"dl"_s,    u"dt"_s,     u"em"_s,       u"figcaption"_s,
        u"figure"_s,  u"font"_s,    u"footer"_s,  u"h1"_s,      u"h2"_s,    u"h3"_s,     u"h4"_s,       u"h5"_s,
        u"h6"_s,      u"header"_s,  u"hr"_s,      u"i"_s,       u"img"_s,   u"ins"_s,    u"kbd"_s,      u"li"_s,
        u"main"_s,    u"mark"_s,    u"nav"_s,     u"nobr"_s,    u"ol"_s,    u"p"_s,      u"pre"_s,      u"q"_s,
        u"s"_s,       u"samp"_s,    u"section"_s, u"small"_s,   u"span"_s,  u"strike"_s, u"strong"_s,   u"sub"_s,
        u"summary"_s, u"sup"_s,     u"table"_s,   u"tbody"_s,   u"td"_s,    u"tfoot"_s,  u"th"_s,       u"thead"_s,
        u"tr"_s,      u"tt"_s,      u"u"_s,       u"ul"_s,      u"var"_s,   u"wbr"_s,
    };
    return elements;
}

bool isVoid(const QString &name)
{
    static const QSet<QString> elements{u"br"_s, u"col"_s, u"hr"_s, u"img"_s, u"wbr"_s};
    return elements.contains(name);
}

// A tag as CommonMark reads one: its name, attributes, '/' before '>'.
const QRegularExpression &tagPattern()
{
    static const QRegularExpression pattern{
        uR"(<(/?)([A-Za-z][A-Za-z0-9]*)((?:\s+[A-Za-z_:][A-Za-z0-9_.:-]*(?:\s*=\s*(?:[^\s"'=<>`]+|'[^']*'|"[^"]*"))?)*\s*)(/?)>)"_s
    };
    return pattern;
}

// <https://…>, <mailto:…>, <name@host>: links, not HTML.
const QRegularExpression &autolinkPattern()
{
    static const QRegularExpression pattern{
        uR"(<(?:[A-Za-z][A-Za-z0-9+.-]*://|mailto:)[^\s<>]*>|<[^\s<>@/]+@[^\s<>@]+>)"_s
    };
    return pattern;
}

QRegularExpressionMatch matchAt(const QRegularExpression &pattern, const QString &text, qsizetype at)
{
    return pattern.match(text, at, QRegularExpression::NormalMatch, QRegularExpression::AnchorAtOffsetMatchOption);
}

// What may start HTML after a '<' (the importer's own test is `<[a-zA-Z]`, and `</` closes).
bool startsMarkup(QChar character)
{
    return (character >= u'a' && character <= u'z') || (character >= u'A' && character <= u'Z') || character == u'/' ||
           character == u'!' || character == u'?';
}

qsizetype runLength(QStringView text, qsizetype at, QChar character)
{
    const QStringView rest{text.sliced(at)};
    return std::ranges::find_if(rest, [character](QChar other) { return other != character; }) - rest.begin();
}

Fence fenceOf(QStringView line)
{
    const qsizetype indent{runLength(line, 0, u' ')};
    if (indent > 3 || indent >= line.size()) {
        return {};
    }
    const QChar mark{line.at(indent)};
    const qsizetype length{mark == u'`' || mark == u'~' ? runLength(line, indent, mark) : 0};
    return length >= 3 ? Fence{.mark = mark, .length = length} : Fence{};
}

// Where the next run of exactly `length` backticks starts in [from, end); -1: none.
qsizetype closingRun(QStringView text, qsizetype from, qsizetype end, qsizetype length)
{
    for (qsizetype at{text.indexOf(u'`', from)}; at >= 0 && at < end; at = text.indexOf(u'`', at)) {
        const qsizetype run{std::min(runLength(text, at, u'`'), end - at)};
        if (run == length) {
            return at;
        }
        at += run;
    }
    return -1;
}

// A line's stretches out of its code spans.
void addOutsideSpans(QStringView text, Range line, QList<Range> &ranges)
{
    qsizetype from{line.start};
    for (qsizetype at{text.indexOf(u'`', from)}; at >= 0 && at < line.end; at = text.indexOf(u'`', at)) {
        const qsizetype length{std::min(runLength(text, at, u'`'), line.end - at)};
        const qsizetype close{closingRun(text, at + length, line.end, length)};
        if (close < 0) {
            at += length;
            continue;
        }
        ranges.emplace_back(Range{.start = from, .end = at});
        from = close + length;
        at = from;
    }
    ranges.emplace_back(Range{.start = from, .end = line.end});
}

// The text out of fenced code blocks and code spans.
QList<Range> outsideCode(const QString &text)
{
    QList<Range> ranges;
    Fence open{};
    for (qsizetype start{0}; start <= text.size();) {
        const qsizetype newline{text.indexOf(u'\n', start)};
        const qsizetype end{newline < 0 ? text.size() : newline};
        const Fence fence{fenceOf(QStringView{text}.sliced(start, end - start))};
        if (open.length > 0) {
            open = fence.mark == open.mark && fence.length >= open.length ? Fence{} : open;
        } else if (fence.length > 0) {
            open = fence;
        } else {
            addOutsideSpans(text, Range{.start = start, .end = end}, ranges);
        }
        start = end + 1;
    }
    return ranges;
}

// The '<' at `at`, which may start HTML: a link or comment skipped, a known tag
// collected, anything else escaped. Where to go on from.
qsizetype classify(const QString &text, qsizetype at, qsizetype end, QList<Tag> &tags, QList<Change> &changes)
{
    if (at + 1 >= end || !startsMarkup(text.at(at + 1))) {
        return at + 1;
    }
    if (const QRegularExpressionMatch link{matchAt(autolinkPattern(), text, at)};
        link.hasMatch() && link.capturedEnd() <= end) {
        return link.capturedEnd();
    }
    if (QStringView{text}.sliced(at).startsWith(u"<!--")) {
        if (const qsizetype close{text.indexOf(u"-->"_s, at + 4)}; close >= 0 && close + 3 <= end) {
            return close + 3;
        }
    }
    if (const QRegularExpressionMatch tag{matchAt(tagPattern(), text, at)};
        tag.hasMatch() && tag.capturedEnd() <= end && knownElements().contains(tag.captured(2).toLower())) {
        tags.emplace_back(Tag{
            .name = tag.captured(2).toLower(),
            .start = at,
            .end = tag.capturedEnd(),
            .closing = !tag.capturedView(1).isEmpty(),
            .selfClosing = !tag.capturedView(4).isEmpty(),
            .kept = false,
        });
        return tag.capturedEnd();
    }
    changes.emplace_back(Change{.at = at, .escape = true});
    return at + 1;
}

// Each opening tag kept with the closing one that ends it; void and self-closed ones alone.
void balance(QList<Tag> &tags)
{
    QList<qsizetype> open;
    for (qsizetype index{0}; index < tags.size(); ++index) {
        Tag &tag{tags[index]};
        if (tag.selfClosing || isVoid(tag.name)) {
            tag.kept = !tag.closing;
            continue;
        }
        if (!tag.closing) {
            open.emplace_back(index);
            continue;
        }
        const auto opening{std::ranges::find_if(open | std::views::reverse, [&tags, &tag](qsizetype other) {
            return tags.at(other).name == tag.name;
        })};
        if (opening.base() == open.begin()) {
            continue;
        }
        tags[*opening].kept = true;
        tag.kept = true;
        // Those opened inside it and left open stay text.
        open.erase(std::prev(opening.base()), open.end());
    }
}

} // namespace

QString importable(const QString &markdown)
{
    QList<Tag> tags;
    QList<Change> changes;
    for (const Range &range : outsideCode(markdown)) {
        for (qsizetype at{markdown.indexOf(u'<', range.start)}; at >= 0 && at < range.end;
             at = markdown.indexOf(u'<', at)) {
            at = classify(markdown, at, range.end, tags, changes);
        }
    }
    balance(tags);
    for (const Tag &tag : tags) {
        if (!tag.kept) {
            changes.emplace_back(Change{.at = tag.start, .escape = true});
        } else if (isVoid(tag.name) && !tag.selfClosing) {
            changes.emplace_back(Change{.at = tag.end - 1, .escape = false});
        }
    }
    if (changes.isEmpty()) {
        return markdown;
    }
    std::ranges::sort(changes, {}, &Change::at);
    QString out;
    out.reserve(markdown.size() + (changes.size() * 3));
    qsizetype from{0};
    for (const Change &change : changes) {
        out += QStringView{markdown}.sliced(from, change.at - from);
        out += change.escape ? u"&lt;"_s : u"/"_s;
        from = change.escape ? change.at + 1 : change.at;
    }
    out += QStringView{markdown}.sliced(from);
    return out;
}

} // namespace kode::plugins::markdown
