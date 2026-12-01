#include "Editing.h"

#include <QFileInfo>

#include <QRegularExpression>

#include <algorithm>
#include <functional>
#include <optional>

using namespace Qt::StringLiterals;

namespace kode::plugins::markdown::editing
{

namespace
{

struct Line {
    qint64 start{0};
    qint64 end{0};
};

// What a line's change makes of its start: `cut` characters replaced by `insert`.
struct Prefix {
    QString insert;
    qint64 cut{0};
};

qint64 lineStart(const QString &text, qint64 position)
{
    return position <= 0 ? 0 : text.lastIndexOf(u'\n', position - 1) + 1;
}

qint64 lineEnd(const QString &text, qint64 position)
{
    const qint64 end{text.indexOf(u'\n', position)};
    return end < 0 ? text.size() : end;
}

// The lines the selection touches (not the one it ends at the start of).
QList<Line> selectedLines(const QString &text, qint64 start, qint64 end)
{
    const qint64 last{end > start && end == lineStart(text, end) ? end - 1 : end};
    QList<Line> lines;
    for (qint64 at{lineStart(text, start)}; at <= last;) {
        const qint64 stop{lineEnd(text, at)};
        lines.emplace_back(Line{.start = at, .end = stop});
        at = stop + 1;
    }
    return lines;
}

bool isBlank(QStringView text)
{
    return text.trimmed().isEmpty();
}

// Each selected line's start changed by `change` (nothing where it answers none).
Result changeLines(
    const QString &text,
    qint64 start,
    qint64 end,
    const std::function<std::optional<Prefix>(QStringView line, qsizetype index)> &change
)
{
    const QList<Line> lines{selectedLines(text, start, end)};
    Result result;
    qint64 shift{0};
    qint64 caret{start};
    for (qsizetype index{0}; index < lines.size(); ++index) {
        const Line &line{lines.at(index)};
        const std::optional<Prefix> prefix{change(QStringView{text}.sliced(line.start, line.end - line.start), index)};
        if (!prefix) {
            continue;
        }
        result.edits.emplace_back(sdk::Edit{.position = line.start, .count = prefix->cut, .text = prefix->insert});
        const qint64 delta{prefix->insert.size() - prefix->cut};
        if (start == end && start >= line.start && start <= line.end) {
            caret = std::max(start + shift + delta, line.start + shift + prefix->insert.size());
        }
        shift += delta;
    }
    if (start == end) {
        result.selectStart = result.selectEnd = caret;
        return result;
    }
    result.selectStart = lines.first().start;
    result.selectEnd = lines.last().end + shift;
    return result;
}

bool isWord(QChar c)
{
    return c.isLetterOrNumber() || c == u'_';
}

// Where a block goes: the caret's line when blank, else after it, apart.
Result block(const QString &text, qint64 start, const QString &body, qint64 selectFrom, qint64 selectLength)
{
    const qint64 from{lineStart(text, start)};
    const qint64 to{lineEnd(text, start)};
    const bool blank{isBlank(QStringView{text}.sliced(from, to - from))};
    const qint64 position{blank ? from : to};
    const qint64 count{blank ? to - from : 0};
    const QString before{blank ? QString{} : u"\n\n"_s};
    const QString after{position + count < text.size() ? u"\n"_s : QString{}};
    const qint64 select{position + before.size() + selectFrom};
    return Result{
        .edits = {sdk::Edit{.position = position, .count = count, .text = before + body + after}},
        .selectStart = select,
        .selectEnd = select + selectLength,
    };
}

const QRegularExpression &listPrefix()
{
    static const QRegularExpression prefix{u"^(\\s*)([-*+]\\s+\\[[ xX]\\]\\s+|[-*+]\\s+|\\d+[.)]\\s+)"_s};
    return prefix;
}

bool isKind(QStringView marker, const QString &kind)
{
    if (kind == "task"_L1) {
        return marker.contains(u'[');
    }
    if (kind == "number"_L1) {
        return !marker.isEmpty() && marker.front().isDigit();
    }
    return !marker.isEmpty() && !marker.front().isDigit() && !marker.contains(u'[');
}

} // namespace

Result wrap(const QString &text, qint64 start, qint64 end, const QString &marker)
{
    const qint64 size{marker.size()};
    if (start == end) {
        while (start > 0 && isWord(text.at(start - 1))) {
            --start;
        }
        while (end < text.size() && isWord(text.at(end))) {
            ++end;
        }
    }
    if (start >= size && QStringView{text}.sliced(start - size).startsWith(marker) &&
        QStringView{text}.sliced(end).startsWith(marker)) {
        return Result{
            .edits =
                {sdk::Edit{.position = start - size, .count = size, .text = {}},
                 sdk::Edit{.position = end, .count = size, .text = {}}},
            .selectStart = start - size,
            .selectEnd = end - size,
        };
    }
    const QStringView selected{QStringView{text}.sliced(start, end - start)};
    if (selected.size() >= 2 * size && selected.startsWith(marker) && selected.endsWith(marker)) {
        return Result{
            .edits =
                {sdk::Edit{.position = start, .count = size, .text = {}},
                 sdk::Edit{.position = end - size, .count = size, .text = {}}},
            .selectStart = start,
            .selectEnd = end - (2 * size),
        };
    }
    return Result{
        .edits =
            {sdk::Edit{.position = start, .count = 0, .text = marker},
             sdk::Edit{.position = end, .count = 0, .text = marker}},
        .selectStart = start + size,
        .selectEnd = end + size,
    };
}

Result heading(const QString &text, qint64 start, qint64 end, qint32 level)
{
    static const QRegularExpression hashes{u"^#{1,6}(\\s+|$)"_s};
    const QString insert{level > 0 ? QString{level, u'#'} + u' ' : QString{}};
    return changeLines(text, start, end, [&insert](QStringView line, qsizetype) -> std::optional<Prefix> {
        if (isBlank(line) && !insert.isEmpty()) {
            return std::nullopt;
        }
        const QRegularExpressionMatch match{hashes.matchView(line)};
        return Prefix{.insert = insert, .cut = match.hasMatch() ? match.capturedLength() : 0};
    });
}

Result quote(const QString &text, qint64 start, qint64 end)
{
    static const QRegularExpression marker{u"^\\s*> ?"_s};
    const QList<Line> lines{selectedLines(text, start, end)};
    const bool quoted{std::ranges::all_of(lines, [&text](const Line &line) {
        const QStringView view{QStringView{text}.sliced(line.start, line.end - line.start)};
        return isBlank(view) || marker.matchView(view).hasMatch();
    })};
    return changeLines(text, start, end, [quoted](QStringView line, qsizetype) -> std::optional<Prefix> {
        if (quoted) {
            const QRegularExpressionMatch match{marker.matchView(line)};
            return match.hasMatch() ? std::optional{Prefix{.insert = {}, .cut = match.capturedLength()}} : std::nullopt;
        }
        return Prefix{.insert = u"> "_s, .cut = 0};
    });
}

Result list(const QString &text, qint64 start, qint64 end, const QString &kind)
{
    const QList<Line> lines{selectedLines(text, start, end)};
    const bool single{lines.size() == 1};
    const bool listed{std::ranges::all_of(lines, [&text, &kind](const Line &line) {
        const QStringView view{QStringView{text}.sliced(line.start, line.end - line.start)};
        const QRegularExpressionMatch match{listPrefix().matchView(view)};
        return isBlank(view) || (match.hasMatch() && isKind(match.capturedView(2), kind));
    })};
    qint32 number{0};
    return changeLines(text, start, end, [&](QStringView line, qsizetype) -> std::optional<Prefix> {
        if (isBlank(line) && !single) {
            return std::nullopt;
        }
        const QRegularExpressionMatch match{listPrefix().matchView(line)};
        const qint64 indent{match.hasMatch() ? match.capturedLength(1) : 0};
        const qint64 cut{match.hasMatch() ? match.capturedLength(2) : 0};
        if (listed) {
            return Prefix{.insert = line.sliced(0, indent).toString(), .cut = indent + cut};
        }
        ++number;
        const QString marker{
            kind == "task"_L1     ? u"- [ ] "_s
            : kind == "number"_L1 ? QString::number(number) + u". "_s
                                  : u"- "_s
        };
        return Prefix{.insert = line.sliced(0, indent) + marker, .cut = indent + cut};
    });
}

Result link(const QString &text, qint64 start, qint64 end, bool image)
{
    const QString selected{text.sliced(start, end - start)};
    const QString bang{image ? u"!"_s : QString{}};
    const bool address{
        selected.startsWith("http://"_L1) || selected.startsWith("https://"_L1) || selected.startsWith("www."_L1)
    };
    if (address) {
        const qint64 caret{start + bang.size() + 1};
        return Result{
            .edits = {sdk::Edit{.position = start, .count = end - start, .text = bang + u"[]("_s + selected + u')'}},
            .selectStart = caret,
            .selectEnd = caret,
        };
    }
    const QString body{bang + u'[' + selected + u"](url)"_s};
    const qint64 url{start + body.size() - 4};
    return Result{
        .edits = {sdk::Edit{.position = start, .count = end - start, .text = body}},
        .selectStart = url,
        .selectEnd = url + 3,
    };
}

Result image(const QString &text, qint64 start, qint64 end, const QString &path)
{
    const QString selected{text.sliced(start, end - start)};
    const QString alt{selected.isEmpty() ? QFileInfo{path}.completeBaseName() : selected};
    // A destination is one word: its spaces escaped.
    const QString body{u"!["_s + alt + u"]("_s + QString{path}.replace(u' ', "%20"_L1) + u')'};
    return Result{
        .edits = {sdk::Edit{.position = start, .count = end - start, .text = body}},
        .selectStart = start + 2,
        .selectEnd = start + 2 + alt.size(),
    };
}

Result table(const QString &text, qint64 start, qint64, qint32 rows, qint32 columns)
{
    columns = std::max(columns, 1);
    QString header{u"|"_s};
    QString rule{u"|"_s};
    QString row{u"|"_s};
    for (qint32 column{1}; column <= columns; ++column) {
        header += u" Column "_s + QString::number(column) + u" |"_s;
        rule += u" --- |"_s;
        row += u"  |"_s;
    }
    QString body{header + u'\n' + rule};
    for (qint32 index{0}; index < std::max(rows, 1); ++index) {
        body += u'\n' + row;
    }
    return block(text, start, body, 2, 8);
}

Result codeBlock(const QString &text, qint64 start, qint64 end)
{
    if (start == end) {
        return block(text, start, u"```\n\n```"_s, 3, 0);
    }
    const qint64 from{lineStart(text, start)};
    const qint64 to{lineEnd(text, end > start && end == lineStart(text, end) ? end - 1 : end)};
    return Result{
        .edits =
            {sdk::Edit{.position = from, .count = 0, .text = u"```\n"_s},
             sdk::Edit{.position = to, .count = 0, .text = u"\n```"_s}},
        .selectStart = from + 3,
        .selectEnd = from + 3,
    };
}

Result rule(const QString &text, qint64 start, qint64)
{
    return block(text, start, u"---"_s, 3, 0);
}

Result math(const QString &text, qint64 start, qint64 end)
{
    if (!QStringView{text}.sliced(start, end - start).contains(u'\n')) {
        return wrap(text, start, end, u"$"_s);
    }
    const qint64 from{lineStart(text, start)};
    const qint64 to{lineEnd(text, end)};
    return Result{
        .edits =
            {sdk::Edit{.position = from, .count = 0, .text = u"$$\n"_s},
             sdk::Edit{.position = to, .count = 0, .text = u"\n$$"_s}},
        .selectStart = from + 3,
        .selectEnd = to + 3,
    };
}

Result footnote(const QString &text, qint64, qint64 end)
{
    static const QRegularExpression label{u"\\[\\^(\\d+)\\]"_s};
    qint32 last{0};
    for (const QRegularExpressionMatch &match : label.globalMatch(text)) {
        last = std::max(last, match.captured(1).toInt());
    }
    const QString reference{u"[^"_s + QString::number(last + 1) + u']'};
    const QString definition{(text.endsWith(u'\n') ? u"\n"_s : u"\n\n"_s) + reference + u": "_s};
    const qint64 caret{text.size() + reference.size() + definition.size()};
    return Result{
        .edits =
            {sdk::Edit{.position = end, .count = 0, .text = reference},
             sdk::Edit{.position = text.size(), .count = 0, .text = definition}},
        .selectStart = caret,
        .selectEnd = caret,
    };
}

} // namespace kode::plugins::markdown::editing
