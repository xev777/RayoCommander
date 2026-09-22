// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDialog>
#include <QStringList>

class QLineEdit;
class QListWidget;

namespace rc::ui {

/// NCD ("Norton Change Directory"): jump straight to a recently-visited directory
/// instead of navigating there step by step. Comandos → Saltar a directorio... (or a
/// dedicated key later). Shows the active panel's directory history, newest first, plus
/// a free-text field for any path.
class NcdDialog : public QDialog {
    Q_OBJECT
public:
    explicit NcdDialog(const QStringList& history, QWidget* parent = nullptr);

    QString chosenPath() const { return m_chosenPath; }

private:
    void accept() override;

    QListWidget* m_list;
    QLineEdit* m_pathEdit;
    QString m_chosenPath;
};

} // namespace rc::ui
