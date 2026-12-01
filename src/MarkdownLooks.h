#pragma once

#include <Kode/Sdk/LineLook.h>

#include <QList>
#include <QString>

// Markdown's live preview: how each line looks in Kode's editor.
namespace kode::plugins::markdown
{

// Each line of `text` (lines end with '\n'), as Markdown shows it: its syntax
// hidden, its emphasis, headings, lists, quotes, tables, code, links and math
// styled (CommonMark, GitHub's tables, tasks, strikethrough and alerts,
// footnotes, wiki links, ==highlights==, math, front matter).
[[nodiscard]] QList<sdk::LineLook> lookLines(const QString &text);

} // namespace kode::plugins::markdown
