#pragma once

#include <QString>

namespace kode::plugins::markdown
{

// `markdown` for QTextDocument's importer (insertMarkdown()), which takes the
// text after an HTML tag left open as HTML until a tag closes it — `Vec<T>`,
// `<int>`, `a <b`: the rest of the text gone. HTML of a known element with its
// end stays, to be shown (void ones closed, `<br>` → `<br/>`, as the importer
// counts them); any other '<' is escaped. Code spans and blocks stay as written.
[[nodiscard]] QString importable(const QString &markdown);

} // namespace kode::plugins::markdown
