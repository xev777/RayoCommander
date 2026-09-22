// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "settings/AppSettings.h"

#include <QDialog>

class QListWidget;

namespace rc::ui {

/// Directory hotlist: jump to a saved favorite, or add/remove the active panel's
/// current directory. FR-014 (bookmarks/favorites).
class BookmarksDialog : public QDialog {
    Q_OBJECT
public:
    BookmarksDialog(settings::AppSettings& settings, QString currentDirectory, QWidget* parent = nullptr);

    QString chosenPath() const { return m_chosenPath; }

private:
    void refreshList();
    void addCurrent();
    void removeSelected();
    void jumpToSelected();

    settings::AppSettings& m_settings;
    QString m_currentDirectory;
    QListWidget* m_list;
    QString m_chosenPath;
};

} // namespace rc::ui
