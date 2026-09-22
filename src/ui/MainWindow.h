// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/CommandId.h"
#include "core/PanelSide.h"
#include "i18n/TranslationManager.h"
#include "settings/AppSettings.h"
#include "ui/theme/ThemeManager.h"

#include <QMainWindow>
#include <QPointer>
#include <array>

namespace rc::operations {
class CopyJob;
}

class QFrame;
class QLabel;
class QMenu;

namespace rc::ui {

class CommandLineWidget;
class FunctionKeyBar;
class PanelItemDelegate;
class PanelTableModel;
class PanelTableView;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);

    // Public so the free helper function buildPanel() (anonymous namespace in
    // MainWindow.cpp) can construct one; MainWindow itself is still the only class with
    // any real logic around it.
    struct Panel {
        QFrame* frame;
        QLabel* pathLabel;
        PanelTableView* view;
        PanelTableModel* model;
        PanelItemDelegate* delegate;
    };

private:
    void buildUi();
    void buildAppMenu();
    void applyTheme();
    void retranslateUi();
    void navigateTo(core::PanelSide side, const QString& path);
    void execute(core::CommandId command, core::PanelSide requestingSide);
    Panel& panel(core::PanelSide side) { return side == core::PanelSide::Left ? m_left : m_right; }

    void startCopy();
    void openUserMenu();
    void openJumpToDirectory();
    void compareDirectories();
    void compareFiles();
    void computeChecksum();
    void openOptions();
    void openViewer();
    void openEditor();
    void openSearch();
    void openBookmarks();
    void openMultiRename();
    void splitFile();
    void joinFiles();

    Panel m_left;
    Panel m_right;
    core::PanelSide m_activeSide = core::PanelSide::Left;

    FunctionKeyBar* m_functionKeyBar = nullptr;
    CommandLineWidget* m_commandLine = nullptr;
    QPointer<operations::CopyJob> m_activeJob;

    ThemeManager m_themeManager;
    i18n::TranslationManager m_translationManager;
    settings::AppSettings m_settings;
};

} // namespace rc::ui
