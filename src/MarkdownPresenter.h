#pragma once

#include "MarkdownLooks.h"
#include "Renderer.h"

#include <Kode/Sdk/Presenter.h>

#include <QList>
#include <QTimer>
#include <QUrl>

namespace kode::plugins::markdown
{

// Markdown's lines as they read (the manifest's presenter): the text parsed
// again once the edits of an event settle (on a worker when it is large),
// Kode told only the lines that look otherwise; the caret's line left to Kode
// to show as typed. Math and diagrams as images once drawn (`Renderer`).
class MarkdownPresenter : public sdk::Presenter
{
    Q_OBJECT
    QML_ELEMENT
public:
    explicit MarkdownPresenter(QObject *parent = nullptr);

    [[nodiscard]] sdk::LineLook look(qint64 line) override;

private:
    void follow();
    void parse();
    void parsed(Parsed parsed);
    // The looks, with the drawings drawn so far.
    void show();

    QList<sdk::LineLook> m_looks;
    // As parsed, without drawings.
    QList<sdk::LineLook> m_parsed;
    QList<Drawing> m_drawings;
    Renderer m_renderer;
    QUrl m_url;
    QTimer m_settle;
    QMetaObject::Connection m_changed;
    QMetaObject::Connection m_state;
    // The version a worker parses; -1: none.
    qint64 m_parsing{-1};
};

} // namespace kode::plugins::markdown
