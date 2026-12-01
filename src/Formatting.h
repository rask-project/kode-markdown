#pragma once

#include <Kode/Sdk/ViewRef.h>

#include <QObject>
#include <QUrl>
#include <QtQmlIntegration/qqmlintegration.h>

namespace kode::plugins::markdown
{

// The toolbar's actions on a view's selection, each one undo step.
class Formatting : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
public:
    explicit Formatting(QObject *parent = nullptr);

    // `marker` around the selection (the word at the caret), or taken away.
    Q_INVOKABLE static void toggleWrap(kode::sdk::ViewRef *view, const QString &marker);
    // The selected lines as a heading of `level` (0: a paragraph).
    Q_INVOKABLE static void setHeading(kode::sdk::ViewRef *view, qint32 level);
    // The selected lines quoted, or not.
    Q_INVOKABLE static void toggleQuote(kode::sdk::ViewRef *view);
    // The selected lines as a list ("bullet", "number", "task"), or not.
    Q_INVOKABLE static void toggleList(kode::sdk::ViewRef *view, const QString &kind);
    // [selection](url), the url selected; ![…](…) for an image.
    Q_INVOKABLE static void insertLink(kode::sdk::ViewRef *view, bool image);
    // An image file, its path relative to the document's folder.
    Q_INVOKABLE static void insertImage(kode::sdk::ViewRef *view, const QUrl &file);
    Q_INVOKABLE static void insertTable(kode::sdk::ViewRef *view, qint32 rows, qint32 columns);
    // The selected lines fenced, or an empty block.
    Q_INVOKABLE static void insertCodeBlock(kode::sdk::ViewRef *view);
    Q_INVOKABLE static void insertRule(kode::sdk::ViewRef *view);
    // $…$ around the selection; $$ on lines of their own around several lines.
    Q_INVOKABLE static void insertMath(kode::sdk::ViewRef *view);
    // [^n] at the caret, its definition at the end.
    Q_INVOKABLE static void insertFootnote(kode::sdk::ViewRef *view);
};

} // namespace kode::plugins::markdown
