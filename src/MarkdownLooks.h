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
