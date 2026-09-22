// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "settings/AppSettings.h"

#include <QDialog>

class QListWidget;

namespace rc::ui {

/// F2 User Menu: pick one of the user's saved commands and run it in the active
/// panel's current directory. "Editar..." opens UserMenuEditorDialog to manage entries.
class UserMenuDialog : public QDialog {
    Q_OBJECT
public:
    UserMenuDialog(settings::AppSettings& settings, QString workingDirectory, QWidget* parent = nullptr);

private:
    void refreshList();
    void runSelected();
    void openEditor();

    settings::AppSettings& m_settings;
    QString m_workingDirectory;
    QListWidget* m_list;
};

} // namespace rc::ui
