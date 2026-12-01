#include "Formatting.h"

#include "Editing.h"

#include <QDir>
#include <QFileInfo>

#include <functional>

#include <Kode/Sdk/DocumentRef.h>
#include <Kode/Sdk/ViewRef.h>

namespace kode::plugins::markdown
{

namespace
{

void apply(sdk::ViewRef *view, const std::function<editing::Result(const QString &, qint64, qint64)> &make)
{
    if (view == nullptr || view->document() == nullptr) {
        return;
    }
    const QString text{view->document()->text()};
    const editing::Result result{make(text, view->selectionStart(), view->selectionEnd())};
    view->edit(result.edits, result.selectStart, result.selectEnd);
    view->focus();
}

} // namespace

Formatting::Formatting(QObject *parent) : QObject{parent} {}

void Formatting::toggleWrap(sdk::ViewRef *view, const QString &marker)
{
    apply(view, [&marker](const QString &text, qint64 start, qint64 end) {
        return editing::wrap(text, start, end, marker);
    });
}

void Formatting::setHeading(sdk::ViewRef *view, qint32 level)
{
    apply(view, [level](const QString &text, qint64 start, qint64 end) {
        return editing::heading(text, start, end, level);
    });
}

void Formatting::toggleQuote(sdk::ViewRef *view)
{
    apply(view, editing::quote);
}

void Formatting::toggleList(sdk::ViewRef *view, const QString &kind)
{
    apply(view, [&kind](const QString &text, qint64 start, qint64 end) {
        return editing::list(text, start, end, kind);
    });
}

void Formatting::insertLink(sdk::ViewRef *view, bool image)
{
    apply(view, [image](const QString &text, qint64 start, qint64 end) {
        return editing::link(text, start, end, image);
    });
}

void Formatting::insertImage(sdk::ViewRef *view, const QUrl &file)
{
    if (view == nullptr || view->document() == nullptr || !file.isLocalFile()) {
        return;
    }
    const QUrl document{view->document()->url()};
    const QString path{
        document.isLocalFile() ? QFileInfo{document.toLocalFile()}.dir().relativeFilePath(file.toLocalFile())
                               : file.toLocalFile()
    };
    apply(view, [&path](const QString &text, qint64 start, qint64 end) {
        return editing::image(text, start, end, path);
    });
}

void Formatting::insertTable(sdk::ViewRef *view, qint32 rows, qint32 columns)
{
    apply(view, [rows, columns](const QString &text, qint64 start, qint64 end) {
        return editing::table(text, start, end, rows, columns);
    });
}

void Formatting::insertCodeBlock(sdk::ViewRef *view)
{
    apply(view, editing::codeBlock);
}

void Formatting::insertRule(sdk::ViewRef *view)
{
    apply(view, editing::rule);
}

void Formatting::insertMath(sdk::ViewRef *view)
{
    apply(view, editing::math);
}

void Formatting::insertFootnote(sdk::ViewRef *view)
{
    apply(view, editing::footnote);
}

} // namespace kode::plugins::markdown
