#pragma once

#include <Kode/Sdk/Types.h>

#include <QList>
#include <QString>

// The toolbar's edits, from a text and its selection [start, end).
namespace kode::plugins::markdown::editing
{

struct Result {
    // By position in the text before them, apart.
    QList<sdk::Edit> edits;
    // In the text after them.
    qint64 selectStart{0};
    qint64 selectEnd{0};
};

[[nodiscard]] Result wrap(const QString &text, qint64 start, qint64 end, const QString &marker);
[[nodiscard]] Result heading(const QString &text, qint64 start, qint64 end, qint32 level);
[[nodiscard]] Result quote(const QString &text, qint64 start, qint64 end);
[[nodiscard]] Result list(const QString &text, qint64 start, qint64 end, const QString &kind);
[[nodiscard]] Result link(const QString &text, qint64 start, qint64 end, bool image);
// ![selection, else the file's name](path), the alternative text selected.
[[nodiscard]] Result image(const QString &text, qint64 start, qint64 end, const QString &path);
[[nodiscard]] Result table(const QString &text, qint64 start, qint64 end, qint32 rows, qint32 columns);
[[nodiscard]] Result codeBlock(const QString &text, qint64 start, qint64 end);
[[nodiscard]] Result rule(const QString &text, qint64 start, qint64 end);
[[nodiscard]] Result math(const QString &text, qint64 start, qint64 end);
[[nodiscard]] Result footnote(const QString &text, qint64 start, qint64 end);

} // namespace kode::plugins::markdown::editing
