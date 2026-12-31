// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/CommandId.h"
#include "core/PanelSide.h"
#include "i18n/TranslationManager.h"
#include "operations/CopyOptions.h"
#include "operations/UndoManager.h"
#include "settings/AppSettings.h"
#include "ui/theme/ThemeManager.h"

#include <QColor>
#include <QIcon>
#include <QHash>
#include <QMainWindow>
#include <QPoint>
#include <QPointer>
#include <QVector>
#include <array>
#include <functional>
#include <optional>

namespace rc::operations {
class CopyJob;
}

class QAction;
class QFileSystemWatcher;
class QComboBox;
class QFrame;
class QLabel;
class QLineEdit;
class QMenu;
class QStackedWidget;
class QTabBar;
class QTimer;
class QAbstractItemView;
class QToolBar;
namespace rc::filesystem { class FileIndex; }
class QCloseEvent;
class QEvent;
namespace rc::ui { class QuickViewWidget; }
class QToolButton;

namespace rc::ui {

class CommandLineWidget;
struct CommandPaletteEntry;
class DriveBar;
class FunctionKeyBar;
class PanelItemDelegate;
class PanelTableModel;
class TerminalPanel;
class ShareService;
class TransferQueueDialog;
class PanelTableView;
class PanelBriefView;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);
    void closeEvent(QCloseEvent* event) override;
    /// While minimized the process gives its idle pages back to the OS (Windows working-set trim), so the
    /// memory Task Manager reports drops to a few MB; they fault back in on demand when you return.
    void changeEvent(QEvent* event) override;
    ~MainWindow() override;

    // Public so the free helper function buildPanel() (anonymous namespace in
    // MainWindow.cpp) can construct one; MainWindow itself is still the only class with
    // any real logic around it.
    struct Panel {
        QFrame* frame;
        QLabel* pathLabel;
        QLabel* activeLight;
        DriveBar* driveBar;
        PanelTableView* table;     // detailed view (Completa/Media/Miniaturas)
        PanelBriefView* brief;     // names in several columns (Breve) -- same model, same selection
        QStackedWidget* views;     // holds the two; only one is visible
        QAbstractItemView* view;   // the one currently shown: what the rest of the window talks to
        PanelTableModel* model;
        PanelItemDelegate* delegate;
        // Coalesces bursts of QFileSystemWatcher::directoryChanged (e.g. every file
        // landing during a large external copy into this folder) into a single refresh
        // instead of re-scanning the directory on every single notification.
        QTimer* watchDebounce;
        // Browser-style navigation history for this specific tab: navigateTo() pushes the
        // path being left onto backHistory (and clears forwardHistory) unless it's a
        // back/forward navigation itself or a same-path refresh -- see navigateTo()'s
        // `recordHistory` parameter.
        QLineEdit* filterEdit = nullptr; // quick filter (Ctrl+F), hidden until used
        QString filterPath;              // folder the filter was typed for
        QStringList backHistory;
        QStringList forwardHistory;
    };

    /// "Pestañas por panel": each side of the dual-pane now holds one or more independent
    /// Panel instances (own model/view/marks/scroll position -- a real tab, not a
    /// remembered path re-navigated to on switch), stacked in `stack` and picked by
    /// `tabBar`. `panel(side)` always resolves to `tabs[activeIndex]`, so every existing
    /// call site that used to reach into m_left/m_right directly keeps working unchanged
    /// -- it's just "the active tab of this side" instead of "the only panel on this side".
    struct PanelTabs {
        QWidget* container; // tabBar + stack, what actually goes in the side-by-side layout
        QTabBar* tabBar;
        QToolButton* newTabButton; // "+" next to the tab bar; disabled at kMaxTabsPerSide
        QStackedWidget* stack;
        QVector<Panel> tabs;
        int activeIndex = 0;
    };

private:
    void buildUi();
    void buildAppMenu();
    void buildToolBar();
    /// Ctrl+Q: shows/hides the preview in place of the inactive side, and refreshes it
    /// from the active panel's cursor row.
    void updateQuickView();
    void syncDirectories();
    /// Right-click on a tab: duplicate, close, close others, open in the other panel.
    void showTabContextMenu(core::PanelSide side, const QPoint& pos);
    /// The row of one-click folder buttons under the toolbar (see AppSettings::bookmarks()).
    void rebuildBookmarksBar();
    void remoteCopy();
    void sendToDevice();
    void chooseReceiveFolder();
    /// Ctrl+Shift+C / context menu: puts the selected items' full paths (or just names) on the
    /// clipboard as text, one per line.
    void copySelectedText(bool fullPath);
    /// Enter on a .zip (or .7z/.tar.gz/.tgz/.tar/.tar.bz2/.tar.xz/.rar via the OS bsdtar):
    /// extracts it into a private temp folder (extractZip() already
    /// refuses Zip-Slip entries) and navigates the panel there, so it browses like any
    /// folder; ".." at its top returns to the folder that holds the archive. It is a
    /// read-only *copy* -- edits inside are not written back to the .zip -- and the temp
    /// folders are removed when the app exits.
    void openArchiveAsFolder(core::PanelSide side, const QString& zipPath);
    /// Path text shown in the panel header: a path inside an opened zip is displayed as
    /// "archive.zip > inner/path" rather than the temp location.
    QString displayPathFor(const QString& path) const;
    /// The archive file `path` lives inside (an opened-zip temp mount), or empty.
    QString archivePathFor(const QString& path) const;
    /// Ctrl+F1/F2/F3: which columns `side`'s panels show (see AppSettings::viewMode()).
    /// Applies to every tab on that side, now and for tabs opened later.
    void setViewMode(core::PanelSide side, int mode);
    void applyViewMode(Panel& p, core::PanelSide side);
    void applyTheme();
    void retranslateUi();
    /// Navigates `side` to `path` without blocking the UI thread even for very large
    /// directories (see PanelTableModel::reloadAsync). `onDone(ok)`, if given, fires once
    /// the panel has actually been updated -- needed by callers that immediately look up a
    /// row in the just-navigated panel (e.g. to select a search/disk-usage result), since
    /// that row doesn't exist yet the instant navigateTo() returns.
    /// `recordHistory`: pushes the path being left onto this tab's back-history stack (and
    /// clears its forward-history) unless false -- used by goBack()/goForward() themselves
    /// so navigating *through* history doesn't also grow it, and by anything that's a
    /// same-directory refresh rather than a real navigation.
    void navigateTo(core::PanelSide side, const QString& path, std::function<void(bool ok)> onDone = nullptr,
                     bool recordHistory = true);
    /// Alt+Left / Alt+Right: browser-style back/forward through this tab's own visited-
    /// directory history (see Panel::backHistory/forwardHistory). No-op if there's nowhere
    /// to go.
    /// Jumps `steps` entries back (or forward) in this tab's history in one go; see the toolbar's
    /// Atrás/Adelante drop-down menus.
    void jumpHistory(core::PanelSide side, bool back, int steps);
    void goBack(core::PanelSide side);
    void goForward(core::PanelSide side);
    /// The actual guts of navigateTo(), taking the target tab's model/label directly
    /// instead of resolving `panel(side)` itself -- lets callers reload a SPECIFIC tab
    /// (e.g. a background tab whose watched directory changed) rather than always "whatever
    /// tab happens to be active on this side right now". See navigateTo()'s body for why
    /// stable pointers matter here.
    void reloadPanel(core::PanelSide side, PanelTableModel* model, QLabel* pathLabel, const QString& path,
                      std::function<void(bool ok)> onDone = nullptr);
    /// Re-points the file system watcher at both panels' current directories, dropping
    /// whatever it was watching before. Called after every successful navigation so
    /// external changes (another program creating/deleting/renaming something here) get
    /// picked up automatically -- see Panel::watchDebounce for how bursts are coalesced.
    void syncFsWatcher();
    void execute(core::CommandId command, core::PanelSide requestingSide);
    PanelTabs& panelTabs(core::PanelSide side) { return side == core::PanelSide::Left ? m_left : m_right; }
    Panel& panel(core::PanelSide side) {
        PanelTabs& t = panelTabs(side);
        return t.tabs[t.activeIndex];
    }
    void updateStatusBar();
    void runShellCommand(const QString& command);
    void showPanelContextMenu(core::PanelSide side, const QPoint& globalPos);

    /// Wires up every signal a Panel needs regardless of which tab/side it belongs to --
    /// factored out of buildUi() so a tab opened later (addTab()) gets exactly the same
    /// behavior as the two tabs created at startup.
    void wirePanelSignals(Panel& p, core::PanelSide side);
    /// Appends a new tab on `side` starting at `path`, makes it the active tab, and
    /// focuses it. `label`, if empty, is derived from `path`'s folder name.
    void addTab(core::PanelSide side, const QString& path, QString label = QString());
    /// Closes tab `index` on `side`. Refuses (no-op) if it's the last tab on that side --
    /// a side always shows *something*. Picks a sensible neighboring tab to activate.
    void closeTab(core::PanelSide side, int index);
    void onTabActivated(core::PanelSide side, int index);
    /// Finds whichever tab on `side` owns `model` (not necessarily the active one -- a
    /// background tab's async navigation can finish after the user has switched away from
    /// it) and refreshes its tab-bar label/tooltip from the model's current path.
    void updateTabLabel(core::PanelSide side, PanelTableModel* model);

    void startCopyOrMove(bool move);
    /// Shared by startCopyOrMove() (F5/F6, always active-side-marked -> other-side) and
    /// pasteFromClipboard() (Ctrl+V, clipboard contents -> active side): builds the
    /// CopyJob, enqueues it on the shared TransferQueueDialog, and wires up the
    /// refresh/undo that fires once it finishes.
    void startTransfer(const QVector<QString>& paths, const QString& destinationDir, bool move,
                        core::PanelSide destinationSide, std::optional<core::PanelSide> sourceSide,
                        const QString& description,
                        std::optional<operations::OverwritePolicy> overwriteOverride = std::nullopt);
    /// Ctrl+C / Ctrl+X: puts the active panel's selected paths on the OS clipboard as a
    /// standard `text/uri-list`, interoperable with Explorer/Finder -- copy or paste
    /// *into* RayoCommander from there works the same way. Cut additionally sets the
    /// Windows shell's "Preferred DropEffect" format so a paste (here or in Explorer)
    /// moves instead of copies; there's no equivalent convention to set elsewhere, so Cut
    /// behaves like Copy on macOS/Linux (paste always copies).
    void copyOrCutToClipboard(bool cut);
    /// Ctrl+V: copies (or moves, if the clipboard was Cut from) whatever files/folders the
    /// OS clipboard is currently holding into the active panel's current directory -- from
    /// RayoCommander itself, or from Explorer/Finder. Silently does nothing if the
    /// clipboard holds no file list.
    void pasteFromClipboard();
    /// Shift+F6 (Total Commander's binding -- F2 here is already "Menú de usuario", per
    /// the original spec): renames the current row in place, immediately, without the
    /// find/replace-pattern machinery openMultiRename() (Ctrl+M) offers for renaming many
    /// files at once.
    void quickRename();
    void commitRename(core::PanelSide side, const QString& oldName, const QString& newName);
    void createDirectory();
    void deleteSelected();
    void openFileProperties();
    void openHelp(int tabIndex = 0);
    void checkForUpdates();
    void openEmptyFolders();
    void customizeToolbar();
    void tagToolbarActions();
    void applyToolbarVisibility();
    void applyToolbarLabels();
    void openQuickFilter();
    void applyNameFilter(Panel& p);
    void openDuplicates();
    QColor menuIconColor() const;
    void refreshIcons();
    void openShortcuts();
    QVector<CommandPaletteEntry> paletteEntries();
    void compressSelectedToArchive();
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
    /// Opens `path` with whatever the OS has associated with its type -- the same thing
    /// double-clicking it in Explorer/Finder does. `elevated` requests the "Ejecutar como
    /// administrador" verb (Windows only; ignored elsewhere, where there's no equivalent
    /// concept via this mechanism). Without it, Windows still elevates on its own when the
    /// target's own manifest requires it (e.g. most installers) -- exactly Explorer's
    /// default-double-click behavior, not something this app decides.
    void openFileWithDefaultApp(const QString& path, bool elevated);
    void openDiskUsageAnalyzer(QString startPath = QString());
    /// Comandos -> "Abrir ruta de red...": prompts for a UNC path (\\servidor\recurso) and
    /// navigates the active panel there. tryNavigateFromInput() already handles typing a
    /// UNC path directly into the command line -- this is the same capability surfaced as
    /// a discoverable menu entry, for anyone who wouldn't think to type it there.
    void openNetworkPath();
    void openCommandPromptHere(bool elevated, QString startPath = QString());
    void openCommandPalette();
    void handleCommandLineInput(const QString& input);
    void undoLastAction();
    void redoLastAction();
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

    PanelTabs m_left;
    PanelTabs m_right;
    core::PanelSide m_activeSide = core::PanelSide::Left;

    FunctionKeyBar* m_functionKeyBar = nullptr;
    CommandLineWidget* m_commandLine = nullptr;
    TerminalPanel* m_terminalPanel = nullptr;
    ShareService* m_share = nullptr; // "Enviar a otro equipo": identity, receiver, discovery
    QuickViewWidget* m_quickView = nullptr;
    /// Opened-zip temp mounts: "<tempBase>/<id>" (the mount's parent -- what ".." from the
    /// mount root lands on) -> the zip file it was extracted from. The extracted content
    /// itself sits in "<tempBase>/<id>/content".
    QHash<QString, QString> m_zipMounts;
    QString m_zipTempBase;
    bool m_quickViewOn = false;
    QToolBar* m_toolBar = nullptr;
    QToolBar* m_bookmarksBar = nullptr;
    filesystem::FileIndex* m_fileIndex = nullptr;
    QLabel* m_freeSpaceLabel = nullptr;
    QString m_iconThemeKey; // last theme the toolbar/menu icons were drawn for
    QComboBox* m_zoomCombo = nullptr; // panel letter size (same as Ctrl+wheel)
    QPointer<operations::CopyJob> m_activeJob;
    TransferQueueDialog* m_transferQueue = nullptr; // lazily created on the first F5/F6
    // Whether each currently in-flight CopyJob is a move (vs. a copy), and which side is
    // its destination/source -- keyed by raw pointer since TransferQueueDialog::
    // jobFinished only identifies the job that way; entries are removed as each job
    // finishes (see startTransfer()). Source side is std::nullopt for a clipboard paste,
    // whose source might not correspond to either visible panel at all (pasted from
    // Explorer, or from a RayoCommander tab that's since navigated elsewhere) -- a move
    // with no known source side refreshes *both* sides defensively instead of guessing.
    QHash<operations::CopyJob*, bool> m_pendingJobIsMove;
    QHash<operations::CopyJob*, core::PanelSide> m_pendingJobDestinationSide;
    QHash<operations::CopyJob*, std::optional<core::PanelSide>> m_pendingJobSourceSide;
    operations::UndoManager m_undoManager;
    QAction* m_undoAction = nullptr;
    QAction* m_redoAction = nullptr;
    QFileSystemWatcher* m_fsWatcher = nullptr;

    ThemeManager m_themeManager;
    i18n::TranslationManager m_translationManager;
    settings::AppSettings m_settings;
};

} // namespace rc::ui
