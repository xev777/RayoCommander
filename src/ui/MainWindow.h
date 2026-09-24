// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/CommandId.h"
#include "core/PanelSide.h"
#include "i18n/TranslationManager.h"
#include "operations/UndoManager.h"
#include "settings/AppSettings.h"
#include "ui/theme/ThemeManager.h"

#include <QHash>
#include <QMainWindow>
#include <QPoint>
#include <QPointer>
#include <QVector>
#include <array>
#include <functional>

namespace rc::operations {
class CopyJob;
}

class QAction;
class QFileSystemWatcher;
class QFrame;
class QLabel;
class QMenu;
class QTimer;

namespace rc::ui {

class CommandLineWidget;
class DriveBar;
class FunctionKeyBar;
class PanelItemDelegate;
class PanelTableModel;
class TerminalPanel;
class TransferQueueDialog;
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
        // Coalesces bursts of QFileSystemWatcher::directoryChanged (e.g. every file
        // landing during a large external copy into this folder) into a single refresh
        // instead of re-scanning the directory on every single notification.
        QTimer* watchDebounce;
    };

private:
    void buildUi();
    void buildAppMenu();
    void applyTheme();
    void retranslateUi();
    /// Navigates `side` to `path` without blocking the UI thread even for very large
    /// directories (see PanelTableModel::reloadAsync). `onDone(ok)`, if given, fires once
    /// the panel has actually been updated -- needed by callers that immediately look up a
    /// row in the just-navigated panel (e.g. to select a search/disk-usage result), since
    /// that row doesn't exist yet the instant navigateTo() returns.
    void navigateTo(core::PanelSide side, const QString& path, std::function<void(bool ok)> onDone = nullptr);
    /// Re-points the file system watcher at both panels' current directories, dropping
    /// whatever it was watching before. Called after every successful navigation so
    /// external changes (another program creating/deleting/renaming something here) get
    /// picked up automatically -- see Panel::watchDebounce for how bursts are coalesced.
    void syncFsWatcher();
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
    void openDiskUsageAnalyzer(QString startPath = QString());
    void openCommandPromptHere(bool elevated, QString startPath = QString());
    void openCommandPalette();
    void handleCommandLineInput(const QString& input);
    void undoLastAction();
    void updateUndoAction();

    /// True (and navigates `side` there) if `input` looks like a filesystem path rather
    /// than a shell command -- a bare "cd <path>" or a path/UNC share that actually
    /// resolves to a directory. Lets the command line double as an address bar, and is
    /// what makes typing e.g. "\\\\fileserver01\\share" jump the panel there instead of
    /// spawning an external shell to run "\\fileserver01\share" as a command.
    bool tryNavigateFromInput(core::PanelSide side, const QString& input);

    /// Source paths for an F5/F6/Delete/Properties-style operation: every marked row in
    /// the given panel, or just the current row if nothing's marked -- the one selection
    /// rule every per-file command in this class needs, so it lives in one place.
    QVector<QString> selectedPaths(Panel& p) const;

    Panel m_left;
    Panel m_right;
    core::PanelSide m_activeSide = core::PanelSide::Left;

    FunctionKeyBar* m_functionKeyBar = nullptr;
    CommandLineWidget* m_commandLine = nullptr;
    TerminalPanel* m_terminalPanel = nullptr;
    QLabel* m_freeSpaceLabel = nullptr;
    QPointer<operations::CopyJob> m_activeJob;
    TransferQueueDialog* m_transferQueue = nullptr; // lazily created on the first F5/F6
    // Whether each currently in-flight CopyJob is a move (vs. a copy) -- keyed by raw
    // pointer since TransferQueueDialog::jobFinished only identifies the job that way;
    // entries are removed as each job finishes (see startCopyOrMove()).
    QHash<operations::CopyJob*, bool> m_pendingJobIsMove;
    operations::UndoManager m_undoManager;
    QAction* m_undoAction = nullptr;
    QFileSystemWatcher* m_fsWatcher = nullptr;

    ThemeManager m_themeManager;
    i18n::TranslationManager m_translationManager;
    settings::AppSettings m_settings;
};

} // namespace rc::ui
