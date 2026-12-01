#pragma once

#include <Kode/Sdk/Presenter.h>

#include <QList>

namespace kode::plugins::markdown
{

// Markdown's lines as they read (the manifest's presenter): the text parsed
// again after each edit, the caret's line left to Kode to show as typed.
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

    QList<sdk::LineLook> m_looks;
    QMetaObject::Connection m_changed;
    QMetaObject::Connection m_state;
};

} // namespace kode::plugins::markdown
