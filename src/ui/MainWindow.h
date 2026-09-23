// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/CommandId.h"
#include "core/PanelSide.h"
#include "i18n/TranslationManager.h"
#include "settings/AppSettings.h"
#include "ui/theme/ThemeManager.h"

#include <QMainWindow>
#include <QPoint>
#include <QPointer>
#include <QVector>
#include <array>

namespace rc::operations {
class CopyJob;
}

class QFrame;
class QLabel;
class QMenu;

namespace rc::ui {

class CommandLineWidget;
class DriveBar;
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
        QLabel* activeLight;
        DriveBar* driveBar;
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
    void updateStatusBar();
    void runShellCommand(const QString& command);
    void showPanelContextMenu(core::PanelSide side, const QPoint& globalPos);

    void startCopyOrMove(bool move);
    void createDirectory();
    void deleteSelected();
    void openFileProperties();
    void openHelp(int tabIndex = 0);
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
    void compressSelected();
    void extractSelectedZip();

    /// Source paths for an F5/F6/Delete/Properties-style operation: every marked row in
    /// the given panel, or just the current row if nothing's marked -- the one selection
    /// rule every per-file command in this class needs, so it lives in one place.
    QVector<QString> selectedPaths(Panel& p) const;

    Panel m_left;
    Panel m_right;
    core::PanelSide m_activeSide = core::PanelSide::Left;

    FunctionKeyBar* m_functionKeyBar = nullptr;
    CommandLineWidget* m_commandLine = nullptr;
    QLabel* m_freeSpaceLabel = nullptr;
    QPointer<operations::CopyJob> m_activeJob;

    ThemeManager m_themeManager;
    i18n::TranslationManager m_translationManager;
    settings::AppSettings m_settings;
};

} // namespace rc::ui
