#pragma once

#include <Kode/Sdk/LineLook.h>

#include <QList>
#include <QString>
#include <QUrl>

// Markdown's live preview: how each line looks in Kode's editor.
namespace kode::plugins::markdown
{

// Each line of `text` (lines end with '\n'), as Markdown shows it: its syntax
// hidden, its emphasis, headings, lists, quotes, tables, code, links and math
// styled (CommonMark, GitHub's tables, tasks, strikethrough and alerts,
// footnotes, wiki links, ==highlights==, math, front matter), HTML's tags
// hidden and their effect shown; images (local files, relative to `base`).
[[nodiscard]] QList<sdk::LineLook> lookLines(const QString &text, const QUrl &base = {});

} // namespace kode::plugins::markdown
