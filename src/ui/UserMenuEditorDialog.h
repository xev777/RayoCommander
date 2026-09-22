// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "settings/AppSettings.h"

#include <QDialog>
#include <QVector>

class QLineEdit;
class QListWidget;

namespace rc::ui {

/// Add/edit/remove F2 user-menu entries (label + command line, run in the active
/// panel's directory). Persists via AppSettings on accept.
class UserMenuEditorDialog : public QDialog {
    Q_OBJECT
public:
    explicit UserMenuEditorDialog(settings::AppSettings& settings, QWidget* parent = nullptr);

private:
    void refreshList();
    void addEntry();
    void removeSelected();
    void save();

    settings::AppSettings& m_settings;
    QVector<settings::UserMenuEntry> m_entries;
    QListWidget* m_list;
    QLineEdit* m_labelEdit;
    QLineEdit* m_commandEdit;
};

} // namespace rc::ui
