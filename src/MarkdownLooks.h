#pragma once

#include <Kode/Sdk/LineLook.h>

#include <QList>
#include <QString>
#include <QUrl>

#include <optional>
#include <utility>

// Markdown's live preview: how each line looks in Kode's editor.
namespace kode::plugins::markdown
{

enum class DrawingKind : quint8 {
    Math,
    Diagram,
};

// A block shown as a drawing: display math (`$$…$$` alone on its lines), a
// ```math or ```mermaid fence.
struct Drawing {
    QString code;
    // Its lines; the last one shows the image, its text hidden from column `from` to `to`.
    qint32 first{0};
    qint32 last{0};
    qint32 from{0};
    qint32 to{0};
    DrawingKind kind{DrawingKind::Math};
    friend bool operator==(const Drawing &, const Drawing &) = default;
};

struct Parsed {
    QList<sdk::LineLook> looks;
    QList<Drawing> drawings;
};

// lookLines()'s looks, and the blocks that may be shown as drawings (as text until they are).
[[nodiscard]] Parsed parse(const QString &text, const QUrl &base = {});

// `drawing` shown in `looks` as `image` (a file URL, its size in points): in
// its last line's place, the other lines collapsed, all shown as typed
// together while a caret is on one.
void showDrawing(
    QList<sdk::LineLook> &looks,
    const Drawing &drawing,
    const QString &image,
    qint32 width,
    qint32 height
);

// Each line of `text` (lines end with '\n'), as Markdown shows it: its syntax
// hidden, its emphasis, headings, lists, quotes, tables, code, links and math
// styled (CommonMark, GitHub's tables, tasks, strikethrough and alerts,
// footnotes, wiki links, ==highlights==, math, front matter), HTML's tags
// hidden and their effect shown; images (local files, relative to `base`).
[[nodiscard]] QList<sdk::LineLook> lookLines(const QString &text, const QUrl &base = {});

// The first and last of `after`'s lines that look otherwise than in `before`
// (the same lines at its start and end left out); none when they look alike.
[[nodiscard]] std::optional<std::pair<qsizetype, qsizetype>>
changedLines(const QList<sdk::LineLook> &before, const QList<sdk::LineLook> &after);

} // namespace kode::plugins::markdown
