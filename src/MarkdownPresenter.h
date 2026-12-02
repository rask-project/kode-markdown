#pragma once

#include <Kode/Sdk/Presenter.h>

#include <QList>
#include <QTimer>
#include <QUrl>

namespace kode::plugins::markdown
{

// Markdown's lines as they read (the manifest's presenter): the text parsed
// again once the edits of an event settle (on a worker when it is large),
// Kode told only the lines that look otherwise; the caret's line left to Kode
// to show as typed.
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
    void parsed(QList<sdk::LineLook> looks);

    QList<sdk::LineLook> m_looks;
    QUrl m_url;
    QTimer m_settle;
    QMetaObject::Connection m_changed;
    QMetaObject::Connection m_state;
    // The version a worker parses; -1: none.
    qint64 m_parsing{-1};
};

} // namespace kode::plugins::markdown
