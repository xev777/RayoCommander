// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/MainWindow.h"
#include "input/KeymapTable.h"
#include "operations/CopyJob.h"
#include "ui/BookmarksDialog.h"
#include "ui/CommandLineWidget.h"
#include "ui/CommandPaletteDialog.h"
#include "ui/DiskUsageDialog.h"
#include "ui/DriveBar.h"
#include "ui/EditorDialog.h"
#include "ui/FunctionKeyBar.h"
#include "ui/HelpDialog.h"
#include "ui/MultiRenameDialog.h"
#include "ui/NcdDialog.h"
#include "ui/OptionsDialog.h"
#include "ui/PanelItemDelegate.h"
#include "ui/PanelTableModel.h"
#include "filesystem/PathUtils.h"
#include "filesystem/ErrorMessages.h"
#include "filesystem/FileIndex.h"
#include "filesystem/PathSafety.h"
#include "filesystem/RecycleBin.h"
#include "operations/ConflictScan.h"
#include "operations/ArchiveCreate.h"
#include "ui/IconFactory.h"
#include "ui/PanelHeaderView.h"
#include "ui/ShortcutsDialog.h"
#include "ui/DuplicatesDialog.h"
#include "ui/EmptyFoldersDialog.h"
#include "ui/ToolbarButtonsDialog.h"
#include "operations/UpdateCheck.h"
#include "ui/ConflictDialog.h"
#include "ui/VolumeMonitor.h"
#include "ui/ImageFormats.h"
#include "ui/QuickViewWidget.h"
#include "ui/RemoteCopyDialog.h"
#include "ui/SendToDeviceDialog.h"
#include "ui/ShareService.h"
#include "ui/SyncDirsDialog.h"
#include "ui/PanelBriefView.h"
#include "ui/PanelTableView.h"
#include "ui/PropertiesDialog.h"
#include "ui/SearchDialog.h"
#include "ui/TerminalPanel.h"
#include "ui/TransferQueueDialog.h"
#include "ui/UserMenuDialog.h"
#include "ui/ViewerDialog.h"
#include "ui/ZipOperations.h"
#include "ui/theme/ClassicTheme.h"
#include "ui/theme/ModernThemes.h"

#include <QApplication>
#include <QClipboard>
#include <filesystem>
#include <QCloseEvent>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDesktopServices>
#include <QDir>
#include <QImageReader>
#include <QFile>
#include <QFileDialog>
#include <QFileSystemWatcher>
#include <QFrame>
#include <QHBoxLayout>
#include <QHash>
#include <QComboBox>
#include <QHeaderView>
#include <QSignalBlocker>
#include <QKeyEvent>
#include <functional>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QProcess>
#include <QProgressDialog>
#include <QRegularExpression>
#include <QSet>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QStatusBar>
#include <QPainter>
#include <QShortcut>
#include <QPixmap>
#include <QStorageInfo>
#include <QStyleHints>
#include <QTabBar>
#include <QStyle>
#include <QTimer>
#include <QUuid>
#include <QToolBar>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>

#include <string>

#ifdef Q_OS_WIN
#include <qt_windows.h>
#include <shellapi.h>
#include <psapi.h>
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "psapi.lib")
// windows.h #defines CreateDirectory to CreateDirectoryW, which collides with the
// rc::core::CommandId::CreateDirectory enumerator used throughout this file -- the app
// never calls the Win32 function directly, so it's safe to just undefine the macro.
#undef CreateDirectory
#endif

namespace rc::ui {

using core::CommandId;
using core::PanelSide;

namespace {

/// "Pestañas por panel" cap: keeps the tab bar from growing unboundedly (and each tab is
/// a full PanelTableModel + async scanner + fs-watcher debounce, not a free-floating
/// bookmark) -- 5 per side is generous for real workflows without letting the "+" button
/// turn into an accidental resource leak.
constexpr int kMaxTabsPerSide = 10;

/// Archive kinds the panel can open "as a folder". Zip uses our own extractor; the rest
/// are handed to the OS's bsdtar (libarchive: 7z, tar+gzip/bzip2/xz, rar -- read-only).
enum class ArchiveKind { None, Zip, Tar };

ArchiveKind archiveKindOf(const QString& fileName) {
    const QString n = fileName.toLower();
    if (n.endsWith(QStringLiteral(".zip")))
        return ArchiveKind::Zip;
    for (const char* ext : { ".7z", ".tar", ".tar.gz", ".tgz", ".tar.bz2", ".tbz2", ".tar.xz", ".txz", ".rar" }) {
        if (n.endsWith(QLatin1String(ext)))
            return ArchiveKind::Tar;
    }
    return ArchiveKind::None;
}

/// Windows: always the real System32/tar.exe (bsdtar) -- a GNU tar earlier on PATH (Git
/// Bash, MSYS) can't read 7z/rar. Elsewhere: whatever "tar" the system provides.
QString systemTarPath() {
#ifdef Q_OS_WIN
    const QString sys = QDir(qEnvironmentVariable("SystemRoot", QStringLiteral("C:/Windows"))).filePath(QStringLiteral("System32/tar.exe"));
    return QFileInfo::exists(sys) ? sys : QString();
#else
    return QStandardPaths::findExecutable(QStringLiteral("tar"));
#endif
}

/// An archive can contain symlinks/junctions pointing anywhere (e.g. at C:/Users).
/// Browsing/deleting through one of those from the temp copy would act on the real
/// target, so strip every link after extraction -- the same "never follow links" rule the
/// rest of the app applies.
void removeLinks(const QString& dir) {
    const auto infos = QDir(dir).entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System);
    for (const QFileInfo& info : infos) {
        const QString path = info.absoluteFilePath();
        if (filesystem::isSymlinkOrJunction(path)) {
            if (!QFile::remove(path))
                QDir().rmdir(path);
        } else if (info.isDir()) {
            removeLinks(path);
        }
    }
}

// Matches ViewerDialog's own (private) looksLikeImage() check -- asking the actually-
// loaded QImageReader plugins rather than a hardcoded extension list keeps this accurate
// to whatever formats this particular build/platform can really decode.
bool isKnownImageExtension(const QString& suffix) {
    return isDecodableImageSuffix(suffix); // knows jpg/tif aliases, unlike a raw format-name comparison
}

Theme themeById(const QString& id) {
    if (id == QLatin1String("dark"))
        return modernDarkTheme();
    if (id == QLatin1String("gray"))
        return modernGrayTheme();
    if (id == QLatin1String("light"))
        return modernLightTheme();
    if (id == QLatin1String("auto")) {
        // "Classic" has no light/dark notion of its own (it's a fixed retro palette), so
        // "auto" picks between the two modern skins only, based on what Windows/macOS/
        // Linux currently reports as the system-wide preference.
        return QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark ? modernDarkTheme()
                                                                                       : modernLightTheme();
    }
    return classicTheme();
}

MainWindow::Panel buildPanel(QWidget* parentForFrame) {
    MainWindow::Panel p{};
    p.frame = new QFrame(parentForFrame);
    p.frame->setFrameShape(QFrame::Box);
    p.frame->setLineWidth(2);

    p.pathLabel = new QLabel(p.frame);
    p.pathLabel->setToolTip(QObject::tr("Ruta actual de este panel"));
    // Ignored: a long path (e.g. "[ZIP] ... (solo lectura...)") must be clipped by the panel,
    // not widen the whole window through the label's own size hint.
    p.pathLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    p.pathLabel->setMinimumWidth(0);
    p.activeLight = new QLabel(p.frame);
    p.activeLight->setFixedSize(12, 12);
    p.activeLight->setToolTip(
        QObject::tr("Indica cuál panel está activo -- Tab cambia entre izquierdo y derecho"));
    p.driveBar = new DriveBar(p.frame);
    p.model = new PanelTableModel(p.frame);
    p.views = new QStackedWidget(p.frame);
    p.table = new PanelTableView(p.views);
    p.table->setModel(p.model);
    p.delegate = new PanelItemDelegate(p.frame);
    p.table->setItemDelegate(p.delegate);
    p.brief = new PanelBriefView(p.views);
    p.brief->setModel(p.model);
    p.brief->setSelectionModel(p.table->selectionModel()); // one cursor for both views
    p.brief->setItemDelegate(p.delegate);
    p.views->addWidget(p.table);
    p.views->addWidget(p.brief);
    p.view = p.table;
    // (PanelTableView makes every column resizable and fits Name to the free width until it is dragged.)
    // Compact defaults for the other columns (Qt's 100 px each left the Name column ~60 px wide, so
    // names came out as "[addins" ...). Still draggable, and double-click on a divider fits content.
    p.table->setColumnWidth(PanelTableModel::ExtensionColumn, 52);
    p.table->setColumnWidth(PanelTableModel::SizeColumn, 84);
    p.table->setColumnWidth(PanelTableModel::ModifiedColumn, 132);
    p.table->setColumnWidth(PanelTableModel::AttributesColumn, 48);
    // Clicking a column header sorts by it (PanelTableModel::sort() does the actual
    // reordering; QTableView wires the click/indicator/toggle-direction machinery
    // automatically once this is on). The other columns stay QHeaderView's default
    // Interactive resize mode -- draggable, and Qt's own built-in double-click-the-
    // divider-to-fit-content gesture already works on them for free.
    // QHeaderView's default sort-indicator order is *Descending*, and setSortingEnabled(true)
    // immediately sorts by whatever the indicator says -- so without this the very first
    // listing came out Z..A.
    p.table->horizontalHeader()->setSortIndicator(PanelTableModel::NameColumn, Qt::AscendingOrder);
    p.table->setSortingEnabled(true);

    p.watchDebounce = new QTimer(p.frame);
    p.watchDebounce->setSingleShot(true);
    p.watchDebounce->setInterval(500);

    auto* topRow = new QHBoxLayout;
    topRow->setContentsMargins(0, 0, 0, 0);
    topRow->addWidget(p.activeLight);
    topRow->addWidget(p.driveBar, 1);

    auto* layout = new QVBoxLayout(p.frame);
    layout->setContentsMargins(2, 2, 2, 2);
    layout->addLayout(topRow);
    layout->addWidget(p.pathLabel);
    p.filterEdit = new QLineEdit(p.frame);
    p.filterEdit->setClearButtonEnabled(true);
    p.filterEdit->setPlaceholderText(QObject::tr("Filtrar por nombre (* y ? sirven de comodín) — Esc para quitar"));
    p.filterEdit->hide();
    layout->addWidget(p.filterEdit);
    layout->addWidget(p.views, 1);

    return p;
}

} // namespace

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    buildUi();

    // Instant-search index: reloaded from its last snapshot in the background; built on first use.
    m_fileIndex = new filesystem::FileIndex(
        QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).filePath(QStringLiteral("name-index.bin")), this);
    // Not loaded here: SearchDialog loads it on first use (FileIndex::ensureAvailable).

    connect(&m_themeManager, &ThemeManager::themeChanged, this, [this](const Theme&) { applyTheme(); });
    connect(&m_translationManager, &i18n::TranslationManager::languageChanged, this,
            [this](const QString&) { retranslateUi(); });
    // Only matters while themeId() == "auto" -- re-resolves and re-applies immediately if
    // the user flips their OS between light/dark mode with the app already open, instead
    // of requiring a restart (or a trip through Opciones) to pick it up.
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, [this](Qt::ColorScheme) {
        if (m_settings.themeId() == QLatin1String("auto"))
            m_themeManager.setTheme(themeById(m_settings.themeId()));
    });

    input::setKeyRemaps(m_settings.keyRemaps());
    m_themeManager.setTheme(themeById(m_settings.themeId()));
    m_translationManager.setLanguage(m_settings.languageId());
    connect(&VolumeMonitor::instance(), &VolumeMonitor::changed, this, [this]() { updateStatusBar(); });

    const QString home = QStandardPaths::writableLocation(QStandardPaths::HomeLocation);
    // "Restaurar sesión": reopen the tabs each side had when the app last closed (folders that
    // no longer exist are skipped; with nothing usable saved, a side starts on the home folder).
    if (m_settings.restoreSession()) {
        const QByteArray geometry = m_settings.windowGeometry();
        if (!geometry.isEmpty())
            restoreGeometry(geometry);
    }
    for (PanelSide side : { PanelSide::Left, PanelSide::Right }) {
        QStringList tabs;
        if (m_settings.restoreSession()) {
            for (const QString& path : m_settings.sessionTabs(side)) {
                if (QFileInfo(path).isDir() && tabs.size() < kMaxTabsPerSide)
                    tabs << path;
            }
        }
        if (tabs.isEmpty())
            tabs << home;
        for (const QString& path : tabs)
            addTab(side, path); // the last one added ends up focused -- the active one is restored below
        if (m_settings.restoreSession())
            panelTabs(side).tabBar->setCurrentIndex(qBound(0, m_settings.sessionActiveTab(side), tabs.size() - 1));
    }

    // A window-wide shortcut (not routed through KeyDispatcher/PanelTableView like the
    // rest of the keybindings) so it fires no matter which child widget currently has
    // focus -- the command line, a panel, anything -- matching how every other app with a
    // command palette behaves.
    auto* paletteAction = new QAction(this);
    paletteAction->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_P));
    connect(paletteAction, &QAction::triggered, this, &MainWindow::openCommandPalette);
    addAction(paletteAction);

    applyTheme();
    panel(PanelSide::Left).view->setFocus();
}

void MainWindow::buildUi() {
    setWindowTitle(tr("RayoCommander"));
    resize(1000, 620);
    m_share = new ShareService(this);
    connect(m_share, &ShareService::statusMessage, this, [this](const QString& text) { statusBar()->showMessage(text, 6000); });
    connect(m_share, &ShareService::filesReceived, this, [this](const QString&) { execute(CommandId::RefreshAll, m_activeSide); });
    buildAppMenu();
    buildToolBar();

    for (PanelSide side : { PanelSide::Left, PanelSide::Right }) {
        PanelTabs& t = panelTabs(side);
        t.container = new QWidget(this);
        t.tabBar = new QTabBar(t.container);
        t.tabBar->setTabsClosable(true);
        t.tabBar->setExpanding(false);
        t.tabBar->setMovable(true);
        t.tabBar->setToolTip(tr("Ctrl+T abre una pestaña nueva en este panel; Ctrl+W cierra la actual; "
                                  "Ctrl+Tab / Ctrl+Shift+Tab cambia entre pestañas."));
        t.stack = new QStackedWidget(t.container);
        connect(t.tabBar, &QTabBar::currentChanged, this, [this, side](int index) { onTabActivated(side, index); });
        connect(t.tabBar, &QTabBar::tabCloseRequested, this, [this, side](int index) { closeTab(side, index); });
        t.tabBar->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(t.tabBar, &QWidget::customContextMenuRequested, this,
                [this, side](const QPoint& pos) { showTabContextMenu(side, pos); });

        t.newTabButton = new QToolButton(t.container);
        t.newTabButton->setText(QStringLiteral("+"));
        t.newTabButton->setAutoRaise(true);
        t.newTabButton->setToolTip(
            tr("Nueva pestaña (duplica la carpeta actual) -- máximo %1 por panel").arg(kMaxTabsPerSide));
        connect(t.newTabButton, &QToolButton::clicked, this, [this, side]() { execute(CommandId::NewTab, side); });

        auto* tabBarRow = new QHBoxLayout;
        tabBarRow->setContentsMargins(0, 0, 0, 0);
        tabBarRow->setSpacing(0);
        tabBarRow->addWidget(t.tabBar, 1);
        tabBarRow->addWidget(t.newTabButton);

        auto* tabsLayout = new QVBoxLayout(t.container);
        tabsLayout->setContentsMargins(0, 0, 0, 0);
        tabsLayout->setSpacing(0);
        tabsLayout->addLayout(tabBarRow);
        tabsLayout->addWidget(t.stack, 1);
    }

    m_fsWatcher = new QFileSystemWatcher(this);
    connect(m_fsWatcher, &QFileSystemWatcher::directoryChanged, this, [this](const QString& path) {
        // Watches every open tab on both sides (see syncFsWatcher()), so a background tab's
        // directory can also trigger its own debounce -- not just the active tab's.
        for (PanelSide side : { PanelSide::Left, PanelSide::Right }) {
            for (Panel& p : panelTabs(side).tabs) {
                if (p.model->currentPath() == path)
                    p.watchDebounce->start(); // (re)start the single-shot debounce
            }
        }
    });

    auto* panelsLayout = new QHBoxLayout;
    m_quickView = new QuickViewWidget(this);
    m_quickView->hide();
    panelsLayout->addWidget(m_left.container);
    panelsLayout->addWidget(m_quickView);
    panelsLayout->addWidget(m_right.container);
    panelsLayout->setStretch(0, 1);
    panelsLayout->setStretch(1, 1);
    panelsLayout->setStretch(2, 1);

    m_commandLine = new CommandLineWidget(this);
    m_commandLine->setToolTip(
        tr("Escribe un comando y presiona Enter: se ejecuta en la terminal del sistema, en la "
           "carpeta del panel activo (cmd en Windows, Terminal en macOS, la terminal disponible en "
           "Linux). También sirve como barra de direcciones: escribe una ruta (\"cd C:\\datos\", "
           "\"D:\\proyectos\" o una ruta de red como \"\\\\servidor\\recurso\") y el panel activo "
           "salta directamente ahí en vez de ejecutarla como comando."));
    connect(m_commandLine, &CommandLineWidget::commandEntered, this, &MainWindow::handleCommandLineInput);
    m_functionKeyBar = new FunctionKeyBar(this);
    connect(m_functionKeyBar, &FunctionKeyBar::commandRequested, this,
            [this](CommandId cmd) { execute(cmd, m_activeSide); });

    // Hidden until Ctrl+` (or Comandos -> Terminal) toggles it -- "un panel inferior
    // desplegable" that drops down above the command line, not a permanent fixture.
    m_terminalPanel = new TerminalPanel(this);
    m_terminalPanel->setVisible(false);
    connect(m_terminalPanel, &TerminalPanel::closeRequested, this,
            [this]() { m_terminalPanel->setVisible(false); });

    auto* central = new QWidget(this);
    auto* rootLayout = new QVBoxLayout(central);
    rootLayout->setContentsMargins(4, 4, 4, 4);
    rootLayout->addLayout(panelsLayout, 1);
    rootLayout->addWidget(m_terminalPanel);
    rootLayout->addWidget(m_commandLine);
    rootLayout->addWidget(m_functionKeyBar);
    setCentralWidget(central);

    m_freeSpaceLabel = new QLabel(this);
    m_freeSpaceLabel->setToolTip(tr("Espacio libre en la unidad del panel activo"));
    statusBar()->addPermanentWidget(m_freeSpaceLabel);
    // Zoom of the panels' letters: predefined steps between a minimum and a maximum (same as Ctrl+wheel).
    m_zoomCombo = new QComboBox(this);
    m_zoomCombo->setToolTip(tr("Zoom de las letras de los paneles (también Ctrl+rueda del ratón, Ctrl++, Ctrl+-, Ctrl+0)"));
    for (int delta = -3; delta <= 8; ++delta)
        m_zoomCombo->addItem(QString(), delta);
    connect(m_zoomCombo, &QComboBox::activated, this, [this](int index) {
        m_settings.setPanelFontDelta(m_zoomCombo->itemData(index).toInt());
        applyTheme();
    });
    statusBar()->addPermanentWidget(m_zoomCombo);
    statusBar()->setVisible(true);
}

void MainWindow::wirePanelSignals(Panel& p, PanelSide side) {
    // Factored out of buildUi() so a tab opened later via addTab() behaves identically to
    // the two tabs created at startup -- every Panel, whichever tab/side it belongs to,
    // needs exactly this same set of connections.
    // Both views (detailed table and the multi-column "Breve" list) speak the same four signals.
    const auto onFocus = [this, side]() {
        m_activeSide = side;
        applyTheme(); // re-paint borders to reflect the newly active panel
        m_commandLine->setPrompt(panel(side).model->currentPath());
        m_terminalPanel->syncPath(panel(side).model->currentPath());
        updateStatusBar();
    };
    const auto onCommand = [this, side](CommandId cmd) { execute(cmd, side); };
    const auto onContext = [this, side](const QPoint& globalPos) { showPanelContextMenu(side, globalPos); };
    const auto onTyped = [this](const QString& typed) { statusBar()->showMessage(tr("Ir a: %1").arg(typed), 1500); };
    connect(p.table, &PanelTableView::commandRequested, this, onCommand);
    connect(p.brief, &PanelBriefView::commandRequested, this, onCommand);
    connect(p.table, &PanelTableView::focusReceived, this, onFocus);
    connect(p.brief, &PanelBriefView::focusReceived, this, onFocus);
    connect(p.table, &PanelTableView::contextMenuRequested, this, onContext);
    connect(p.brief, &PanelBriefView::contextMenuRequested, this, onContext);
    connect(p.table, &PanelTableView::typeAheadChanged, this, onTyped);
    connect(p.brief, &PanelBriefView::typeAheadChanged, this, onTyped);

    // Quick filter box (Ctrl+F). Tabs live in vectors that can move, so the panel is looked up by its model.
    {
        const QPointer<PanelTableModel> model(p.model);
        const auto find = [this, side, model]() -> Panel* {
            for (Panel& tab : panelTabs(side).tabs)
                if (tab.model == model.data())
                    return &tab;
            return nullptr;
        };
        const auto closeFilter = [find]() {
            if (Panel* t = find(); t && t->filterEdit) {
                t->filterEdit->clear();
                t->filterEdit->hide();
                t->view->setFocus();
            }
        };
        connect(p.filterEdit, &QLineEdit::textChanged, this, [this, find](const QString&) {
            if (Panel* t = find()) {
                t->filterPath = t->model->currentPath();
                applyNameFilter(*t);
            }
        });
        connect(p.filterEdit, &QLineEdit::returnPressed, this, [find]() {
            if (Panel* t = find())
                t->view->setFocus(); // keep the filter, go back to the list
        });
        auto* escape = new QShortcut(QKeySequence(Qt::Key_Escape), p.filterEdit);
        escape->setContext(Qt::WidgetShortcut);
        connect(escape, &QShortcut::activated, this, closeFilter);
        // New listing (refresh, sort...): hidden rows are per row number, so apply the filter again --
        // or drop it when the panel went to another folder.
        const auto reapply = [this, find, closeFilter]() {
            Panel* t = find();
            if (!t || !t->filterEdit || t->filterEdit->text().isEmpty())
                return;
            if (t->filterPath != t->model->currentPath())
                closeFilter();
            else
                applyNameFilter(*t);
        };
        connect(p.model, &QAbstractItemModel::modelReset, this, reapply);
        connect(p.model, &QAbstractItemModel::layoutChanged, this, reapply);
    }
    connect(p.table->selectionModel(), &QItemSelectionModel::currentRowChanged, this, [this, side]() {
        if (side == m_activeSide && m_quickViewOn)
            updateQuickView();
    });
    applyViewMode(p, side);
    if (const QString saved = m_settings.columnState(side); !saved.isEmpty())
        p.table->restoreWidths(saved);
    connect(p.table, &QTableView::doubleClicked, this,
            [this, side](const QModelIndex&) { execute(CommandId::EnterDirectory, side); });
    connect(p.brief, &QListView::doubleClicked, this,
            [this, side](const QModelIndex&) { execute(CommandId::EnterDirectory, side); });
    connect(p.model, &PanelTableModel::filesDropped, this,
            [this, side](const QStringList& paths, const QString& destinationDir, bool move) {
                const QString description = move ? tr("Mover %1 elemento(s) a %2").arg(paths.size()).arg(destinationDir)
                                                 : tr("Copiar %1 elemento(s) a %2").arg(paths.size()).arg(destinationDir);
                // Same path as F5/F6/paste: conflict dialog, free-space check, protections, queue, undo.
                // Source unknown (it may be the other panel or another application): both panels refresh.
                startTransfer(QVector<QString>(paths.begin(), paths.end()), destinationDir, move, side, std::nullopt, description);
            });
    connect(p.delegate, &PanelItemDelegate::thumbnailReady, p.table->viewport(), QOverload<>::of(&QWidget::update));
    connect(p.delegate, &PanelItemDelegate::thumbnailReady, p.brief->viewport(), QOverload<>::of(&QWidget::update));
    connect(p.driveBar, &DriveBar::usageClicked, this, [this, side]() {
        m_activeSide = side; // the bar belongs to this side: analyze *its* current folder's drive
        openDiskUsageAnalyzer(panel(side).model->currentPath());
    });
    connect(p.driveBar, &DriveBar::driveSelected, this, [this, side](const QString& path) { navigateTo(side, path); });
    connect(p.model, &QAbstractItemModel::dataChanged, this, [this, side]() {
        if (side == m_activeSide)
            updateStatusBar();
    });
    connect(p.model, &QAbstractItemModel::modelReset, this, [this, side]() {
        if (side == m_activeSide)
            updateStatusBar();
    });
    // Captures model/pathLabel by pointer (stable -- see reloadPanel()) rather than `p` by
    // reference, since `p` lives inside a QVector<Panel> that reallocates on addTab()/
    // closeTab(); this way the right tab reloads even if it's a background tab, or if other
    // tabs have been opened/closed on this side since wirePanelSignals() ran.
    connect(p.watchDebounce, &QTimer::timeout, this, [this, side, model = p.model, pathLabel = p.pathLabel]() {
        reloadPanel(side, model, pathLabel, model->currentPath());
    });
}

void MainWindow::addTab(PanelSide side, const QString& path, QString label) {
    PanelTabs& t = panelTabs(side);
    if (t.tabs.size() >= kMaxTabsPerSide)
        return; // "+" is disabled at the cap too; this guards Ctrl+T/the command palette

    Panel p = buildPanel(t.stack);
    wirePanelSignals(p, side);
    t.stack->addWidget(p.frame);
    t.tabs.push_back(p);
    const int index = t.tabs.size() - 1;

    t.tabBar->addTab(label.isEmpty() ? tr("(nueva)") : label);
    t.tabBar->setTabToolTip(index, path);
    // Explicit rather than relying solely on QTabBar's own currentChanged: for the very
    // first tab on a side, Qt may or may not consider that a "change" from index -1, and
    // onTabActivated() is idempotent, so calling it ourselves guarantees the new tab is
    // truly wired up as active regardless of Qt's exact signal timing here.
    t.tabBar->setCurrentIndex(index);
    onTabActivated(side, index);
    t.newTabButton->setEnabled(t.tabs.size() < kMaxTabsPerSide);

    // navigateTo() itself refreshes this tab's label once the scan completes (it now
    // resolves the owning tab by model pointer, not index, so this is safe even if more
    // tabs are opened/closed before the scan finishes).
    navigateTo(side, path);
}

void MainWindow::changeEvent(QEvent* event) {
    QMainWindow::changeEvent(event);
#ifdef Q_OS_WIN
    if (event->type() == QEvent::WindowStateChange && isMinimized()) {
        QTimer::singleShot(1500, this, [this]() {
            if (isMinimized()) // still minimized after the pause: nobody is looking at the window
                EmptyWorkingSet(GetCurrentProcess());
        });
    }
#endif
}

void MainWindow::closeEvent(QCloseEvent* event) {
    for (PanelSide side : { PanelSide::Left, PanelSide::Right }) {
        const PanelTabs& t = panelTabs(side);
        QStringList paths;
        for (const Panel& p : t.tabs) {
            const QString path = p.model->currentPath();
            if (!path.isEmpty() && !archivePathFor(path).isEmpty())
                paths << QFileInfo(archivePathFor(path)).absolutePath(); // an opened zip's temp copy is gone next run
            else if (!path.isEmpty())
                paths << path;
        }
        m_settings.saveSessionSide(side, paths, t.tabBar->currentIndex());
        const int active = t.tabBar->currentIndex();
        if (active >= 0 && active < t.tabs.size())
            m_settings.setColumnState(side, t.tabs[active].table->widthsState());
    }
    m_settings.setWindowGeometry(saveGeometry());
    QMainWindow::closeEvent(event);
}

void MainWindow::showTabContextMenu(PanelSide side, const QPoint& pos) {
    PanelTabs& t = panelTabs(side);
    const int index = t.tabBar->tabAt(pos);
    if (index < 0 || index >= t.tabs.size())
        return;
    const QString path = t.tabs[index].model->currentPath();
    const bool atCap = t.tabs.size() >= kMaxTabsPerSide;

    QMenu menu(this);
    QAction* duplicate = menu.addAction(tr("Duplicar pestaña"));
    duplicate->setEnabled(!atCap);
    if (atCap)
        duplicate->setToolTip(tr("Máximo %1 pestañas por panel").arg(kMaxTabsPerSide));
    QAction* openOther = menu.addAction(tr("Abrir esta carpeta en el otro panel"));
    menu.addSeparator();
    QAction* close = menu.addAction(tr("Cerrar pestaña"));
    close->setEnabled(t.tabs.size() > 1);
    QAction* closeOthers = menu.addAction(tr("Cerrar las demás pestañas"));
    closeOthers->setEnabled(t.tabs.size() > 1);
    menu.addSeparator();
    QAction* copyPath = menu.addAction(tr("Copiar ruta"));

    QAction* chosen = menu.exec(t.tabBar->mapToGlobal(pos));
    if (!chosen)
        return;
    if (chosen == duplicate) {
        addTab(side, path); // the new tab opens on (and becomes) the duplicated folder
    } else if (chosen == openOther) {
        navigateTo(core::otherPanel(side), path);
    } else if (chosen == close) {
        closeTab(side, index);
    } else if (chosen == closeOthers) {
        // Highest index first so earlier indexes stay valid while removing.
        for (int i = t.tabs.size() - 1; i >= 0; --i) {
            if (i != index)
                closeTab(side, i);
        }
    } else if (chosen == copyPath) {
        QGuiApplication::clipboard()->setText(QDir::toNativeSeparators(path));
    }
}

void MainWindow::closeTab(PanelSide side, int index) {
    PanelTabs& t = panelTabs(side);
    if (t.tabs.size() <= 1 || index < 0 || index >= t.tabs.size())
        return; // a side always shows *something* -- refuse to close the last tab

    const Panel closing = t.tabs[index];
    t.tabs.removeAt(index);
    t.stack->removeWidget(closing.frame);
    t.tabBar->removeTab(index); // may synchronously retarget currentChanged; onTabActivated() below is authoritative either way
    closing.frame->deleteLater(); // cascades: view/model/driveBar/delegate/watchDebounce are all its children

    onTabActivated(side, qMin(index, t.tabs.size() - 1));
    t.newTabButton->setEnabled(t.tabs.size() < kMaxTabsPerSide);
}

void MainWindow::onTabActivated(PanelSide side, int index) {
    PanelTabs& t = panelTabs(side);
    if (index < 0 || index >= t.tabs.size())
        return;
    t.activeIndex = index;
    t.stack->setCurrentIndex(index);
    // Focusing the tab's view triggers wirePanelSignals()'s focusReceived handler, which
    // is what actually re-syncs m_activeSide/theme/command line/terminal/status bar for
    // "the active tab of this side" -- no need to duplicate that here.
    t.tabs[index].view->setFocus();
}

void MainWindow::updateTabLabel(PanelSide side, PanelTableModel* model) {
    PanelTabs& t = panelTabs(side);
    for (int index = 0; index < t.tabs.size(); ++index) {
        if (t.tabs[index].model != model)
            continue;
        const QString path = model->currentPath();
        QString name = QFileInfo(path).fileName();
        // Inside an opened archive the temp folder's own name ("content") means nothing --
        // label the tab with the archive instead.
        if (const QString archive = archivePathFor(path); !archive.isEmpty())
            name = QFileInfo(archive).fileName();
        // A drive root ("C:/", "/") has no file name of its own -- fall back to the full
        // path rather than showing an empty tab label.
        t.tabBar->setTabText(index, name.isEmpty() ? path : name);
        t.tabBar->setTabToolTip(index, path);
        return;
    }
    // The tab may have been closed while its navigation was still in flight -- nothing to
    // update in that case.
}

QColor MainWindow::menuIconColor() const {
    return QApplication::palette().color(QPalette::WindowText);
}

// Re-draws every toolbar/menu icon in the colors of the current theme (a dark toolbar needs light icons).
void MainWindow::refreshIcons() {
    const QColor toolbarColor = m_themeManager.current().menuForeground;
    const auto refresh = [](const QList<QAction*>& actions, const QColor& color) {
        for (QAction* action : actions) {
            const int id = action->property("rcIcon").toInt();
            if (id != 0)
                action->setIcon(makeIcon(static_cast<Icon>(id), color));
        }
    };
    if (m_toolBar)
        refresh(m_toolBar->actions(), toolbarColor);
    const QColor menuColor = menuIconColor();
    for (QAction* top : menuBar()->actions()) {
        if (!top->menu())
            continue;
        refresh(top->menu()->actions(), menuColor);
        for (QAction* sub : top->menu()->actions()) {
            if (sub->menu())
                refresh(sub->menu()->actions(), menuColor);
        }
    }
}

void MainWindow::buildAppMenu() {
    // Visible by default -- F9 (ToggleAppMenu, see execute()) still hides/shows it, but
    // starting hidden surprised users expecting the conventional "menu bar is just there"
    // behavior every other app on the system already has.
    auto* menu = menuBar();
    menu->setVisible(true);

    // One helper for every entry: text, the command it runs and (optionally) its icon.
    const auto add = [this](QMenu* target, const QString& text, CommandId cmd, Icon icon = Icon::None) -> QAction* {
        QAction* action = target->addAction(text, this, [this, cmd]() { execute(cmd, m_activeSide); });
        if (icon != Icon::None) {
            action->setIcon(makeIcon(icon, menuIconColor()));
            action->setProperty("rcIcon", static_cast<int>(icon));
        }
        return action;
    };

    // ---- Archivos: what you do TO files, grouped: undo | open | copy/move | clipboard | create/delete |
    // batch tools | compress | quit.
    auto* filesMenu = menu->addMenu(tr("Archivos"));
    m_undoAction = add(filesMenu, tr("Deshacer\tCtrl+Z"), CommandId::Undo, Icon::Undo);
    m_undoAction->setStatusTip(
        tr("Revierte la última copia, movimiento, renombrado o carpeta creada (no aplica a Borrar: "
           "restaura ese archivo desde la papelera del sistema)"));
    updateUndoAction();
    filesMenu->addSeparator();
    add(filesMenu, tr("Ver\tF3"), CommandId::OpenViewer, Icon::View);
    add(filesMenu, tr("Editar\tF4"), CommandId::OpenEditor, Icon::Edit);
    filesMenu->addSeparator();
    add(filesMenu, tr("Copiar\tF5"), CommandId::CopySelected, Icon::Copy)
        ->setStatusTip(tr("Copia los archivos marcados (o el actual) al otro panel"));
    add(filesMenu, tr("Mover\tF6"), CommandId::MoveSelected, Icon::Move)
        ->setStatusTip(tr("Mueve los archivos marcados (o el actual) al otro panel"));
    filesMenu->addSeparator();
    add(filesMenu, tr("Copiar al portapapeles\tCtrl+C"), CommandId::ClipboardCopy, Icon::Copy)
        ->setStatusTip(tr("Copia los archivos marcados (o el actual) al portapapeles del sistema -- "
                           "interoperable con el Explorador/Finder"));
    add(filesMenu, tr("Cortar al portapapeles\tCtrl+X"), CommandId::ClipboardCut)
        ->setStatusTip(tr("Como copiar, pero al pegar mueve en vez de copiar"));
    add(filesMenu, tr("Pegar\tCtrl+V"), CommandId::ClipboardPaste, Icon::Paste)
        ->setStatusTip(tr("Copia (o mueve, si se cortó) lo que haya en el portapapeles a la carpeta actual"));
    filesMenu->addSeparator();
    add(filesMenu, tr("Crear directorio\tF7"), CommandId::CreateDirectory, Icon::NewFolder)
        ->setStatusTip(tr("Crea una carpeta nueva en el panel activo"));
    add(filesMenu, tr("Renombrar\tF2"), CommandId::QuickRename, Icon::Rename)
        ->setStatusTip(tr("Renombra el elemento actual de inmediato"));
    add(filesMenu, tr("Borrar\tF8"), CommandId::DeleteSelected, Icon::Delete)
        ->setStatusTip(tr("Envía los archivos marcados (o el actual) a la papelera"));
    add(filesMenu, tr("Propiedades...\tAlt+Enter"), CommandId::FileProperties, Icon::Properties)
        ->setStatusTip(tr("Nombre, fechas y atributos del archivo/carpeta actual"));
    filesMenu->addSeparator();
    add(filesMenu, tr("Renombrado múltiple...\tCtrl+M"), CommandId::MultiRename, Icon::Rename);
    add(filesMenu, tr("Comparar archivos..."), CommandId::CompareFiles, Icon::Compare);
    add(filesMenu, tr("Sumas de verificación (MD5/SHA-256)..."), CommandId::ComputeChecksum);
    add(filesMenu, tr("Dividir archivo..."), CommandId::SplitFile);
    add(filesMenu, tr("Unir archivos..."), CommandId::JoinFiles);
    filesMenu->addSeparator();
    add(filesMenu, tr("Comprimir a ZIP..."), CommandId::CompressToZip, Icon::Zip)
        ->setStatusTip(tr("Crea un archivo .zip con los elementos marcados (o el actual)"));
    add(filesMenu, tr("Comprimir a 7z / tar.gz..."), CommandId::CompressToArchive, Icon::Zip);
    add(filesMenu, tr("Extraer aquí"), CommandId::ExtractHere)
        ->setStatusTip(tr("Extrae el .zip seleccionado a una subcarpeta con su mismo nombre"));
    filesMenu->addSeparator();
    add(filesMenu, tr("Salir\tF10"), CommandId::Quit, Icon::Exit);

    // ---- Panel: how you move around and what the panels show (navigation, views, tabs, bookmarks).
    auto* panelMenu = menu->addMenu(tr("Panel"));
    add(panelMenu, tr("Atrás\tAlt+Izquierda"), CommandId::NavigateBack, Icon::Back);
    add(panelMenu, tr("Adelante\tAlt+Derecha"), CommandId::NavigateForward, Icon::Forward);
    add(panelMenu, tr("Subir a la carpeta padre"), CommandId::ParentDirectory, Icon::Up);
    add(panelMenu, tr("Refrescar panel"), CommandId::RefreshPanel, Icon::Refresh);
    panelMenu->addSeparator();
    add(panelMenu, tr("Marcadores...\tCtrl+D"), CommandId::Bookmarks, Icon::Bookmarks);
    add(panelMenu, tr("Saltar a directorio (NCD)..."), CommandId::JumpToDirectory, Icon::Folder);
    add(panelMenu, tr("Abrir ruta de red..."), CommandId::OpenNetworkPath, Icon::Network);
    add(panelMenu, tr("Filtrar el panel por nombre"), CommandId::QuickFilter, Icon::Filter);
    panelMenu->addSeparator();
    auto* viewMenu = panelMenu->addMenu(makeIcon(Icon::View, menuIconColor()), tr("Vista"));
    viewMenu->menuAction()->setProperty("rcIcon", static_cast<int>(Icon::View));
    add(viewMenu, tr("Vista breve (nombres en columnas)\tCtrl+F1"), CommandId::ViewBrief);
    add(viewMenu, tr("Vista media (nombre, tamaño, fecha)\tCtrl+F2"), CommandId::ViewMedium);
    add(viewMenu, tr("Vista completa\tCtrl+F3"), CommandId::ViewFull);
    add(viewMenu, tr("Vista de miniaturas\tCtrl+F4"), CommandId::ViewThumbnails);
    add(panelMenu, tr("Vista rápida (Ctrl+Q)"), CommandId::QuickView, Icon::QuickView);
    auto* tabsMenu = panelMenu->addMenu(makeIcon(Icon::Tabs, menuIconColor()), tr("Pestañas"));
    tabsMenu->menuAction()->setProperty("rcIcon", static_cast<int>(Icon::Tabs));
    add(tabsMenu, tr("Nueva pestaña\tCtrl+T"), CommandId::NewTab);
    add(tabsMenu, tr("Cerrar pestaña\tCtrl+W"), CommandId::CloseTab);
    add(tabsMenu, tr("Pestaña siguiente\tCtrl+Tab"), CommandId::NextTab);
    add(tabsMenu, tr("Pestaña anterior\tCtrl+Shift+Tab"), CommandId::PreviousTab);

    // ---- Comandos: tools that work on folders and disks, then the command line.
    auto* commandsMenu = menu->addMenu(tr("Comandos"));
    add(commandsMenu, tr("Buscar archivos...\tAlt+F7"), CommandId::Search, Icon::Search);
    add(commandsMenu, tr("Buscar duplicados..."), CommandId::FindDuplicates, Icon::Duplicates);
    add(commandsMenu, tr("Buscar carpetas vacías..."), CommandId::FindEmptyFolders, Icon::EmptyFolder);
    add(commandsMenu, tr("Espacio en disco..."), CommandId::DiskUsageAnalyzer, Icon::Disk);
    commandsMenu->addSeparator();
    add(commandsMenu, tr("Comparar directorios"), CommandId::CompareDirectories, Icon::Compare);
    add(commandsMenu, tr("Sincronizar directorios...\tCtrl+Shift+S"), CommandId::SyncDirectories, Icon::Sync);
    add(commandsMenu, tr("Copiar desde/hacia servidor FTP/SFTP...\tCtrl+Shift+F"), CommandId::RemoteCopy, Icon::Server);
    add(commandsMenu, tr("Enviar a otro equipo..."), CommandId::SendToDevice, Icon::Network)
        ->setStatusTip(tr("Envía los archivos marcados a otro equipo con RayoCommander de tu misma red"));
    QAction* receiveAction = commandsMenu->addAction(tr("Recibir archivos de otros equipos"));
    receiveAction->setCheckable(true);
    receiveAction->setChecked(m_share->receiving());
    receiveAction->setStatusTip(tr("Permite que otros equipos de tu red te envíen archivos (siempre te pedirá confirmación). Desactivado por defecto"));
    connect(receiveAction, &QAction::toggled, this, [this, receiveAction](bool on) {
        if (!m_share->setReceiving(on)) {
            const QSignalBlocker blocker(receiveAction);
            receiveAction->setChecked(false);
            QMessageBox::warning(this, tr("Recibir archivos"), tr("No se pudo abrir un puerto de red para recibir."));
            return;
        }
        statusBar()->showMessage(on ? tr("Recibiendo archivos de otros equipos: activado") : tr("Recibiendo archivos de otros equipos: desactivado"), 4000);
    });
    commandsMenu->addAction(tr("Carpeta de recepción..."), this, [this]() { chooseReceiveFolder(); })
        ->setStatusTip(tr("Elige dónde se guardan los archivos que recibes de otros equipos"));
    commandsMenu->addSeparator();
    add(commandsMenu, tr("Menú de usuario...\tF12"), CommandId::UserMenu, Icon::Commands);
    add(commandsMenu, tr("Símbolo del sistema aquí"), CommandId::OpenCommandPromptHere, Icon::Terminal);
#if defined(Q_OS_WIN)
    add(commandsMenu, tr("Símbolo del sistema aquí (administrador)"), CommandId::OpenCommandPromptHereElevated, Icon::Terminal);
#endif
    add(commandsMenu, tr("Terminal integrado\tCtrl+`"), CommandId::ToggleTerminal, Icon::Terminal);

    auto* optionsMenu = menu->addMenu(tr("Opciones"));
    add(optionsMenu, tr("Configuración..."), CommandId::OpenOptions, Icon::Settings);
    add(optionsMenu, tr("Atajos de teclado..."), CommandId::EditShortcuts, Icon::Keyboard);
    add(optionsMenu, tr("Botones de la barra de herramientas..."), CommandId::CustomizeToolbar, Icon::Toolbar);
    auto* fontMenu = optionsMenu->addMenu(tr("Tamaño de letra de los paneles"));
    add(fontMenu, tr("Más grande	Ctrl++"), CommandId::PanelFontLarger);
    add(fontMenu, tr("Más pequeña	Ctrl+-"), CommandId::PanelFontSmaller);
    add(fontMenu, tr("Tamaño original	Ctrl+0"), CommandId::PanelFontReset);
    QAction* labelsAction = optionsMenu->addAction(tr("Botones con texto e iconos"));
    labelsAction->setCheckable(true);
    labelsAction->setChecked(m_settings.toolbarLabels());
    labelsAction->setStatusTip(tr("Muestra un texto corto bajo cada icono de la barra (desmarcado: solo iconos, más compacta)"));
    connect(labelsAction, &QAction::toggled, this, [this](bool on) {
        m_settings.setToolbarLabels(on);
        if (m_toolBar)
            applyToolbarLabels();
    });

    auto* helpMenu = menu->addMenu(tr("Ayuda"));
    add(helpMenu, tr("Ayuda\tF1"), CommandId::OpenHelp, Icon::Help);
    add(helpMenu, tr("Buscar actualizaciones..."), CommandId::CheckUpdates, Icon::Update);
    helpMenu->addAction(tr("Acerca de..."), this, [this]() { openHelp(1); });
}

void MainWindow::buildToolBar() {
    // Standard-pixmap icons (via the current widget style) rather than bundled image
    // assets: always available with no extra files to ship, and automatically matches
    // whatever icon language the user's OS/style already uses -- exactly the same
    // reasoning DriveBar's capacity colors and the Dark/Light themes' QFileIconProvider
    // icons already follow elsewhere in this app.
    m_toolBar = addToolBar(tr("Barra de herramientas"));
    m_toolBar->setObjectName(QStringLiteral("mainToolBar")); // QMainWindow state save/restore wants this set
    m_toolBar->setMovable(false);
    m_toolBar->setToolButtonStyle(Qt::ToolButtonIconOnly);
    QToolBar* toolBar = m_toolBar;

    const QColor iconColor = m_themeManager.current().menuForeground;
    auto addTool = [&](Icon icon, const QString& tooltip, CommandId cmd) {
        QAction* action = toolBar->addAction(makeIcon(icon, iconColor), tooltip, this,
                                              [this, cmd]() { execute(cmd, m_activeSide); });
        action->setToolTip(tooltip);
        action->setProperty("rcIcon", static_cast<int>(icon));
        return action;
    };

    QAction* backAction = addTool(Icon::Back, tr("Atrás (Alt+Izquierda)"), CommandId::NavigateBack);
    QAction* forwardAction = addTool(Icon::Forward, tr("Adelante (Alt+Derecha)"), CommandId::NavigateForward);
    // Small arrow next to Atrás/Adelante: the visited-folder history (of the active tab), nearest
    // first -- jump several steps at once, like a browser's long-press on Back.
    for (const bool back : { true, false }) {
        auto* button = qobject_cast<QToolButton*>(toolBar->widgetForAction(back ? backAction : forwardAction));
        if (!button)
            continue;
        auto* menu = new QMenu(button);
        button->setMenu(menu);
        button->setPopupMode(QToolButton::MenuButtonPopup);
        connect(menu, &QMenu::aboutToShow, this, [this, menu, back]() {
            menu->clear();
            const Panel& p = panel(m_activeSide);
            const QStringList& list = back ? p.backHistory : p.forwardHistory;
            if (list.isEmpty()) {
                menu->addAction(tr("(vacío)"))->setEnabled(false);
                return;
            }
            const int shown = qMin(list.size(), 20);
            for (int step = 1; step <= shown; ++step) {
                const QString path = list.at(list.size() - step);
                QString name = QFileInfo(path).fileName();
                if (name.isEmpty())
                    name = QDir::toNativeSeparators(path);
                QAction* entry = menu->addAction(name);
                entry->setToolTip(QDir::toNativeSeparators(path));
                entry->setStatusTip(QDir::toNativeSeparators(path));
                connect(entry, &QAction::triggered, this, [this, back, step]() { jumpHistory(m_activeSide, back, step); });
            }
        });
    }
    addTool(Icon::Up, tr("Subir un nivel (Retroceso)"), CommandId::ParentDirectory);
    addTool(Icon::Refresh, tr("Refrescar (Ctrl+R) -- vuelve a leer la carpeta, sin perder el cursor ni lo marcado; Ctrl+Shift+R refresca ambos paneles"), CommandId::RefreshPanel);
    toolBar->addSeparator();
    // The everyday file operations, one click away (the same commands as the function-key bar and the menus).
    addTool(Icon::View, tr("Ver el archivo actual (F3)"), CommandId::OpenViewer);
    addTool(Icon::Edit, tr("Editar el archivo actual (F4)"), CommandId::OpenEditor);
    addTool(Icon::Copy, tr("Copiar al otro panel (F5)"), CommandId::CopySelected);
    addTool(Icon::Move, tr("Mover al otro panel (F6)"), CommandId::MoveSelected);
    addTool(Icon::Undo, tr("Deshacer (Ctrl+Z)"), CommandId::Undo);
    toolBar->addSeparator();
    addTool(Icon::NewFolder, tr("Crear directorio... (F7)"), CommandId::CreateDirectory);
    addTool(Icon::Delete, tr("Borrar (F8)"), CommandId::DeleteSelected);
    toolBar->addSeparator();
    addTool(Icon::Search, tr("Buscar archivos... (Alt+F7)"), CommandId::Search);
    addTool(Icon::Bookmarks, tr("Marcadores... (Ctrl+D)"), CommandId::Bookmarks);
    addTool(Icon::Disk, tr("Espacio en disco..."), CommandId::DiskUsageAnalyzer);
    addTool(Icon::Terminal, tr("Terminal integrado (Ctrl+`)"), CommandId::ToggleTerminal);
    toolBar->addSeparator();
    addTool(Icon::QuickView, tr("Vista rápida del archivo en el otro panel (Ctrl+Q)"), CommandId::QuickView);
    addTool(Icon::Sync, tr("Sincronizar directorios (Ctrl+Mayús+S)"), CommandId::SyncDirectories);
    addTool(Icon::Zip, tr("Comprimir a ZIP"), CommandId::CompressToZip);
    addTool(Icon::Server, tr("Copiar desde/hacia un servidor (Ctrl+Mayús+F)"), CommandId::RemoteCopy);
    addTool(Icon::Transfers, tr("Transferencias en curso"), CommandId::ShowTransfers);
    toolBar->addSeparator();
    // The command palette has no CommandId of its own (openCommandPalette() is called
    // directly, not routed through execute()), so it's wired by hand instead of through
    // addTool()'s CommandId-based lambda.
    QAction* paletteAction = toolBar->addAction(makeIcon(Icon::Commands, iconColor),
                                                 tr("Paleta de comandos (Ctrl+Shift+P)"), this,
                                                 &MainWindow::openCommandPalette);
    paletteAction->setProperty("rcIcon", static_cast<int>(Icon::Commands));
    paletteAction->setToolTip(tr("Paleta de comandos (Ctrl+Shift+P)"));
    addTool(Icon::Settings, tr("Configuración..."), CommandId::OpenOptions);
    tagToolbarActions();
    applyToolbarVisibility();

    // Second row: one-click bookmark buttons (the same list Ctrl+D manages).
    addToolBarBreak();
    m_bookmarksBar = addToolBar(tr("Barra de marcadores"));
    m_bookmarksBar->setObjectName(QStringLiteral("bookmarksBar"));
    m_bookmarksBar->setMovable(false);
    m_bookmarksBar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    for (QAction* menuAction : menuBar()->actions()) {
        if (menuAction->menu() && menuAction->text() == tr("Opciones"))
            menuAction->menu()->addAction(m_bookmarksBar->toggleViewAction());
    }
    rebuildBookmarksBar();
}

void MainWindow::rebuildBookmarksBar() {
    if (!m_bookmarksBar)
        return;
    m_bookmarksBar->clear();
    const QStringList bookmarks = m_settings.bookmarks();
    QStyle* st = style();

    QAction* star = m_bookmarksBar->addAction(tr("★ Marcadores:"));
    star->setToolTip(tr("Carpetas favoritas: clic para ir a ellas en el panel activo; clic derecho para más opciones."));
    star->setEnabled(false);

    for (const QString& path : bookmarks) {
        const QFileInfo info(path);
        QString name = info.fileName();
        if (name.isEmpty())
            name = QDir::toNativeSeparators(path); // a drive root has no file name
        auto* button = new QToolButton(m_bookmarksBar);
        button->setText(name);
        button->setIcon(st->standardIcon(QStyle::SP_DirIcon));
        button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        button->setToolTip(tr("%1\nClic: abrir en el panel activo — clic derecho: más opciones")
                               .arg(QDir::toNativeSeparators(path)));
        button->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(button, &QToolButton::clicked, this, [this, path]() {
            if (!QFileInfo(path).isDir()) {
                statusBar()->showMessage(tr("La carpeta ya no existe: %1").arg(QDir::toNativeSeparators(path)), 5000);
                return;
            }
            navigateTo(m_activeSide, path);
            panel(m_activeSide).view->setFocus();
        });
        connect(button, &QWidget::customContextMenuRequested, this, [this, button, path](const QPoint& pos) {
            QMenu menu(this);
            QAction* here = menu.addAction(tr("Abrir en el panel activo"));
            QAction* other = menu.addAction(tr("Abrir en el otro panel"));
            QAction* newTab = menu.addAction(tr("Abrir en una pestaña nueva"));
            menu.addSeparator();
            QAction* remove = menu.addAction(tr("Quitar de marcadores"));
            QAction* chosen = menu.exec(button->mapToGlobal(pos));
            if (chosen == here) {
                navigateTo(m_activeSide, path);
            } else if (chosen == other) {
                navigateTo(core::otherPanel(m_activeSide), path);
            } else if (chosen == newTab) {
                addTab(m_activeSide, path);
            } else if (chosen == remove) {
                m_settings.removeBookmark(path);
                rebuildBookmarksBar();
            }
        });
        m_bookmarksBar->addWidget(button);
    }
    if (bookmarks.isEmpty()) {
        auto* hint = new QLabel(tr(" Sin marcadores todavía — pulsa ＋ para guardar la carpeta actual"), m_bookmarksBar);
        m_bookmarksBar->addWidget(hint);
    }

    m_bookmarksBar->addSeparator();
    QAction* add = m_bookmarksBar->addAction(tr("＋ Agregar"));
    add->setToolTip(tr("Agregar la carpeta del panel activo a marcadores"));
    connect(add, &QAction::triggered, this, [this]() {
        const QString current = panel(m_activeSide).model->currentPath();
        if (!current.isEmpty()) {
            m_settings.addBookmark(current);
            rebuildBookmarksBar();
        }
    });
    QAction* manage = m_bookmarksBar->addAction(tr("⚙ Administrar"));
    manage->setToolTip(tr("Administrar marcadores (Ctrl+D)"));
    connect(manage, &QAction::triggered, this, [this]() { openBookmarks(); });
}

// Re-assigning an identical style sheet still makes Qt re-polish the widget; applyTheme() runs on every
// focus change and zoom step, so only touch widgets whose style really changed.
static void setStyleIfChanged(QWidget* widget, const QString& style) {
    if (widget->styleSheet() != style)
        widget->setStyleSheet(style);
}

void MainWindow::applyTheme() {
    const Theme& theme = m_themeManager.current();
    // The panels' letters can be made bigger/smaller (Ctrl+wheel, Ctrl++/-); the rest of the window keeps the theme's size.
    Theme panelTheme = theme;
    if (m_zoomCombo) {
        // Labels are percentages of the theme's own size; the combo follows Ctrl+wheel / keys too.
        const int base = qMax(1, theme.monospaceFont.pointSize());
        const QSignalBlocker blocker(m_zoomCombo);
        for (int i = 0; i < m_zoomCombo->count(); ++i)
            m_zoomCombo->setItemText(i, QStringLiteral("%1 %").arg(qRound((base + m_zoomCombo->itemData(i).toInt()) * 100.0 / base)));
        const int at = m_zoomCombo->findData(m_settings.panelFontDelta());
        m_zoomCombo->setCurrentIndex(at >= 0 ? at : m_zoomCombo->findData(0));
    }
    if (panelTheme.monospaceFont.pointSize() > 0)
        panelTheme.monospaceFont.setPointSize(qBound(7, panelTheme.monospaceFont.pointSize() + m_settings.panelFontDelta(), 24));

    for (PanelSide side : { PanelSide::Left, PanelSide::Right }) {
        PanelTabs& t = panelTabs(side);
        // Only the active tab of each side shows the "which panel is active" styling; every
        // OTHER tab (including background tabs on the currently-focused side) is painted as
        // inactive, since it isn't the one the keyboard is pointed at.
        setStyleIfChanged(t.tabBar, QStringLiteral(
            "QTabBar { background-color: %1; }"
            "QTabBar::tab { background-color: %1; color: %2; padding: 5px 12px; border: 1px solid %4; border-bottom: none; }"
            "QTabBar::tab:selected { background-color: %3; color: %5; }"
            "QTabBar::tab:hover:!selected { background-color: %4; }")
                                    .arg(theme.menuBackground.name(), theme.menuForeground.name(), theme.selectionBackground.name(),
                                         theme.inactivePanelBorder.name(), theme.selectionForeground.name()));
        setStyleIfChanged(t.newTabButton, QStringLiteral("QToolButton { background-color: %1; color: %2; border: none; padding: 4px 10px; }"
                                                      "QToolButton:hover { background-color: %3; }")
                                          .arg(theme.menuBackground.name(), theme.menuForeground.name(), theme.selectionBackground.name()));
        for (int i = 0; i < t.tabs.size(); ++i) {
            Panel& p = t.tabs[i];
            const bool active = side == m_activeSide && i == t.activeIndex;
            const QColor border = active ? theme.activePanelBorder : theme.inactivePanelBorder;
            setStyleIfChanged(p.frame, QStringLiteral("QFrame { background-color: %1; border: 2px solid %2; }")
                                        .arg(theme.panelBackground.name(), border.name()));
            setStyleIfChanged(p.pathLabel, QStringLiteral("color: %1; background-color: %2;")
                                            .arg(theme.menuForeground.name(), theme.menuBackground.name()));
            p.pathLabel->setFont(panelTheme.monospaceFont);
            // The "which panel is active" light: a bright green dot for the active panel, a
            // dim gray one for the other -- an explicit indicator alongside the border-color
            // change, for at-a-glance clarity independent of theme/border contrast.
            setStyleIfChanged(p.activeLight, 
                QStringLiteral("background-color: %1; border-radius: 6px; border: 1px solid %2;")
                    .arg(active ? QStringLiteral("#2ECC40") : QStringLiteral("#777777"), theme.menuBackground.name()));
            p.driveBar->setTheme(theme);
            static_cast<PanelHeaderView*>(p.table->horizontalHeader())->setArrowColor(theme.menuForeground);
            setStyleIfChanged(p.table, QStringLiteral("QTableView { background-color: %1; }"
                                                  "QHeaderView::section { background-color: %2; color: %3; border: none;"
                                                  " border-right: 1px solid %4; padding: 2px 4px; }"
                                                  "QHeaderView::up-arrow, QHeaderView::down-arrow { image: none; width: 0px; height: 0px; }")
                                       .arg(theme.panelBackground.name(), theme.menuBackground.name(),
                                            theme.menuForeground.name(), theme.inactivePanelBorder.name()));
            setStyleIfChanged(p.brief, QStringLiteral("background-color: %1;").arg(theme.panelBackground.name()));
            p.delegate->setTheme(panelTheme);
            p.table->horizontalHeader()->setFont(panelTheme.monospaceFont);
            p.delegate->setCompact(m_settings.compactPanels());
            // Row heights are cached from the delegate's sizeHint() the first time each
            // row is laid out; a plain viewport repaint won't re-query them, so a
            // compact-mode toggle needs this explicit nudge to actually change row height
            // on screen instead of just the text getting smaller inside the old rows.
            // Fixed height from the delegate, not per-row resize-to-contents: rows added by a
            // later reload/sort otherwise kept Qt's 30 px default and the list came out uneven.
            p.table->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
            p.table->verticalHeader()->setDefaultSectionSize(
                p.delegate->sizeHint(QStyleOptionViewItem(), QModelIndex()).height());
            p.brief->setCellSize(m_settings.compactPanels() ? 190 : 230, p.delegate->sizeHint(QStyleOptionViewItem(), QModelIndex()).height());
            p.table->viewport()->update();
            p.brief->viewport()->update();
        }
    }

    m_functionKeyBar->setTheme(theme);
    m_commandLine->setTheme(theme);
    m_terminalPanel->setTheme(theme);

    menuBar()->setStyleSheet(QStringLiteral("QMenuBar { background-color: %1; color: %2; }"
                                             "QMenuBar::item:selected { background-color: %3; }")
                                  .arg(theme.menuBackground.name(), theme.menuForeground.name(),
                                       theme.selectionBackground.name()));
    setStyleIfChanged(m_toolBar, QStringLiteral("QToolBar { background-color: %1; border: none; spacing: 2px; }"
                                             "QToolButton { color: %3; }"
                                             "QToolButton:hover { background-color: %2; }")
                                  .arg(theme.menuBackground.name(), theme.selectionBackground.name(),
                                       theme.menuForeground.name()));
    const QString iconKey = theme.id + menuIconColor().name() + theme.menuForeground.name();
    if (iconKey != m_iconThemeKey) { // icons only change with the theme, not with focus or zoom
        m_iconThemeKey = iconKey;
        refreshIcons();
    }
    setStyleIfChanged(m_bookmarksBar, QStringLiteral("QToolBar { background-color: %1; border: none; spacing: 3px; }"
                                                  "QToolButton { color: %3; padding: 1px 6px; }"
                                                  "QToolButton:hover { background-color: %2; }"
                                                  "QLabel { color: %3; }")
                                       .arg(theme.menuBackground.name(), theme.selectionBackground.name(),
                                            theme.menuForeground.name()));
}

void MainWindow::retranslateUi() {
    setWindowTitle(tr("RayoCommander"));
    // Menus and toolbars take their texts when they are built, so build them again in the new language.
    if (m_toolBar && m_bookmarksBar) {
        menuBar()->clear();
        buildAppMenu();
        removeToolBar(m_toolBar);
        removeToolBar(m_bookmarksBar);
        m_toolBar->deleteLater();
        m_bookmarksBar->deleteLater();
        m_toolBar = nullptr;
        m_bookmarksBar = nullptr;
        buildToolBar();
        applyTheme();
        m_toolBar->show();
        m_bookmarksBar->show();
    }
    // Panel headers/menus re-query tr() the next time they paint; PanelTableModel's
    // headerData() already calls tr() live, so a viewport update is enough here.
    for (PanelSide side : { PanelSide::Left, PanelSide::Right }) {
        for (Panel& p : panelTabs(side).tabs) {
            p.table->viewport()->update();
            p.brief->viewport()->update();
        }
    }
}

QString MainWindow::archivePathFor(const QString& path) const {
    for (auto it = m_zipMounts.constBegin(); it != m_zipMounts.constEnd(); ++it) {
        const QString root = it.key() + QStringLiteral("/content");
        if (path == root || path.startsWith(root + QLatin1Char('/')))
            return it.value();
    }
    return {};
}

QString MainWindow::displayPathFor(const QString& path) const {
    for (auto it = m_zipMounts.constBegin(); it != m_zipMounts.constEnd(); ++it) {
        const QString root = it.key() + QStringLiteral("/content");
        if (path == root || path.startsWith(root + QLatin1Char('/'))) {
            const QString inner = path.mid(root.size());
            return QStringLiteral("[ZIP] %1%2  (%3)")
                .arg(QDir::toNativeSeparators(it.value()), QDir::toNativeSeparators(inner),
                     tr("solo lectura: los cambios no se guardan en el archivo"));
        }
    }
    return path;
}

void MainWindow::openArchiveAsFolder(PanelSide side, const QString& zipPath) {
    if (m_zipTempBase.isEmpty()) {
        const QDir temp(QStandardPaths::writableLocation(QStandardPaths::TempLocation));
        // Unpredictable name, owner-only permissions: on Linux/macOS a shared /tmp must not let another user
        // pre-create (or later read) the folder where opened archives are unpacked.
        m_zipTempBase = temp.filePath(QStringLiteral("RayoCommander_zip_%1_%2")
                                          .arg(QCoreApplication::applicationPid())
                                          .arg(QUuid::createUuid().toString(QUuid::Id128).left(12)));
        QDir().mkpath(m_zipTempBase);
        QFile::setPermissions(m_zipTempBase, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
        // A crash or forced kill skips the destructor's cleanup; sweep copies left by a
        // previous run (untouched for over a day, so never another live instance's).
        const auto stale = temp.entryInfoList({ QStringLiteral("RayoCommander_zip_*") }, QDir::Dirs | QDir::NoDotAndDotDot);
        for (const QFileInfo& info : stale) {
            if (info.lastModified().daysTo(QDateTime::currentDateTime()) >= 1)
                QDir(info.absoluteFilePath()).removeRecursively();
        }
    }
    const QString mountParent = QDir(m_zipTempBase).filePath(
        QString::fromLatin1(QCryptographicHash::hash(zipPath.toUtf8(), QCryptographicHash::Sha1).toHex().left(12)));
    const QString content = mountParent + QStringLiteral("/content");

    if (!m_zipMounts.contains(mountParent)) {
        QDir().mkpath(content);
        QProgressDialog progress(tr("Abriendo %1...").arg(QFileInfo(zipPath).fileName()), tr("Cancelar"), 0, 100, this);
        progress.setWindowModality(Qt::WindowModal);
        progress.setMinimumDuration(400);
        QString error;
        bool ok = false;
        if (archiveKindOf(zipPath) == ArchiveKind::Zip) {
            ok = extractZip(zipPath, content, &error, [&progress](int current, int total) {
                progress.setMaximum(total);
                progress.setValue(current);
                return !progress.wasCanceled();
            });
        } else {
            const QString tar = systemTarPath();
            if (tar.isEmpty()) {
                error = tr("No se encontró la herramienta \"tar\" del sistema, necesaria para este formato.");
            } else {
                // No -P: bsdtar's default refuses absolute paths and ".." entries.
                QProcess proc;
                proc.setProgram(tar);
                proc.setArguments({ QStringLiteral("-xf"), QDir::toNativeSeparators(zipPath), QStringLiteral("-C"),
                                    QDir::toNativeSeparators(content) });
                proc.setProcessChannelMode(QProcess::MergedChannels);
                proc.start();
                progress.setRange(0, 0); // busy indicator: tar reports no progress
                bool diskNearlyFull = false;
                while (!proc.waitForFinished(100)) {
                    QCoreApplication::processEvents();
                    // A malicious or corrupt archive can expand to terabytes (a "tar bomb"): stop before the disk is full.
                    if (QStorageInfo(content).bytesAvailable() < 512LL * 1024 * 1024) {
                        diskNearlyFull = true;
                        proc.kill();
                        proc.waitForFinished(2000);
                        break;
                    }
                    if (progress.wasCanceled()) {
                        proc.kill();
                        proc.waitForFinished(2000);
                        break;
                    }
                }
                if (diskNearlyFull) {
                    ok = false;
                    error = tr("El archivo se expande a más espacio del disponible; se detuvo la extracción para no llenar el disco.");
                } else if (progress.wasCanceled()) {
                    ok = false;
                } else if (proc.exitStatus() != QProcess::NormalExit || proc.exitCode() != 0) {
                    error = tr("No se pudo abrir el archivo:\n%1")
                                .arg(QString::fromLocal8Bit(proc.readAll()).left(600));
                } else {
                    removeLinks(content);
                    ok = true;
                }
            }
        }
        if (!ok) {
            QDir(mountParent).removeRecursively();
            if (!error.isEmpty())
                QMessageBox::warning(this, tr("Abrir archivo comprimido"), error);
            return;
        }
        m_zipMounts.insert(mountParent, zipPath);
    }
    navigateTo(side, content);
}

MainWindow::~MainWindow() {
    // Only this process's own opened-zip copies -- the folder name carries our PID.
    if (!m_zipTempBase.isEmpty())
        QDir(m_zipTempBase).removeRecursively();
}

void MainWindow::navigateTo(PanelSide side, const QString& path, std::function<void(bool ok)> onDone,
                             bool recordHistory) {
    // ".." from an opened zip's top level lands on its temp parent: send the user back to
    // the folder that actually holds the archive instead.
    if (const auto mount = m_zipMounts.constFind(QDir::cleanPath(path)); mount != m_zipMounts.constEnd()) {
        navigateTo(side, QFileInfo(mount.value()).absolutePath(), std::move(onDone), recordHistory);
        return;
    }
    Panel& p = panel(side);
    // Only a real move to a different directory grows history -- a same-path refresh
    // (RefreshPanel, the fs-watcher debounce) or an empty currentPath() (a brand new tab
    // that hasn't loaded anything yet) shouldn't leave a no-op/garbage entry behind.
    bool pushedHistory = false;
    if (recordHistory && !p.model->currentPath().isEmpty() && path != p.model->currentPath()) {
        p.backHistory.push_back(p.model->currentPath());
        p.forwardHistory.clear();
        pushedHistory = true;
    }
    // If the folder turns out to be unreachable we stay where we were, so the entry just added to
    // the back-history (the folder we never left) must not stay behind.
    if (pushedHistory) {
        QPointer<PanelTableModel> modelGuard(p.model);
        auto inner = std::move(onDone);
        onDone = [this, modelGuard, side, inner = std::move(inner)](bool ok) {
            if (!ok && modelGuard) {
                for (Panel& tab : panelTabs(side).tabs) {
                    if (tab.model == modelGuard && !tab.backHistory.isEmpty())
                        tab.backHistory.removeLast();
                }
            }
            if (inner)
                inner(ok);
        };
    }
    // Resolved to stable pointers up front and handed to reloadPanel() rather than letting
    // it re-derive panel(side) itself: PanelTabs::tabs is a QVector<Panel>, whose
    // references/pointers are NOT stable across addTab()/closeTab() (possible reallocation
    // or index shift). p.model/p.pathLabel themselves ARE stable (heap QObjects parented to
    // p.frame), so pinning those means an in-flight scan always lands on the right tab
    // regardless of what tab changes happen on this side meanwhile.
    reloadPanel(side, p.model, p.pathLabel, path, onDone);
}

void MainWindow::jumpHistory(PanelSide side, bool back, int steps) {
    Panel& p = panel(side);
    QStringList& from = back ? p.backHistory : p.forwardHistory;
    QStringList& to = back ? p.forwardHistory : p.backHistory;
    if (steps < 1 || steps > from.size())
        return;
    // The folder being left goes onto the opposite stack, followed by the ones skipped on the
    // way (nearest first), so "forward" from the target retraces exactly the same path.
    to.push_back(p.model->currentPath());
    for (int i = 0; i < steps - 1; ++i)
        to.push_back(from.takeLast());
    const QString target = from.takeLast();
    navigateTo(side, target, nullptr, /*recordHistory=*/false);
}

void MainWindow::goBack(PanelSide side) {
    Panel& p = panel(side);
    if (p.backHistory.isEmpty())
        return;
    const QString target = p.backHistory.takeLast();
    p.forwardHistory.push_back(p.model->currentPath());
    navigateTo(side, target, nullptr, /*recordHistory=*/false);
}

void MainWindow::goForward(PanelSide side) {
    Panel& p = panel(side);
    if (p.forwardHistory.isEmpty())
        return;
    const QString target = p.forwardHistory.takeLast();
    p.backHistory.push_back(p.model->currentPath());
    navigateTo(side, target, nullptr, /*recordHistory=*/false);
}

void MainWindow::reloadPanel(PanelSide side, PanelTableModel* model, QLabel* pathLabel, const QString& path,
                              std::function<void(bool ok)> onDone) {
    // Set immediately, before the (async) scan even starts: for an ordinary folder the
    // real update below lands within a handful of milliseconds and overwrites this before
    // it's ever seen, but for a folder large enough that the scan takes a visible moment,
    // this is what tells the user their click/Enter actually registered instead of the
    // panel just sitting there looking unresponsive.
    pathLabel->setText(tr("%1 (cargando…)").arg(displayPathFor(path)));

    // What to restore once the new listing is in: for a refresh of the *same* folder, the cursor row
    // and the marked items (by name -- a refresh must not throw away a selection in progress); for
    // going *up*, the cursor lands on the folder we just left, as in any file manager.
    QAbstractItemView* viewForModel = nullptr;
    for (Panel& tab : panelTabs(side).tabs) {
        if (tab.model == model)
            viewForModel = tab.view;
    }
    QString keepName;
    int keepRow = -1;
    QSet<QString> keepMarks;
    const QString previousPath = model->currentPath();
    if (viewForModel && !previousPath.isEmpty()) {
        if (QDir::cleanPath(previousPath) == QDir::cleanPath(path)) {
            const int r = viewForModel->currentIndex().row();
            if (r >= 0 && r < model->rowCount()) {
                keepName = model->entryAt(r).name;
                keepRow = r;
            }
            for (int row = 0; row < model->rowCount(); ++row) {
                if (model->isMarked(row))
                    keepMarks.insert(model->entryAt(row).name);
            }
        } else if (QFileInfo(previousPath).absolutePath() == QDir::cleanPath(path)) {
            keepName = QFileInfo(previousPath).fileName();
        }
    }
    QPointer<QAbstractItemView> viewGuard(viewForModel);

    model->reloadAsync(path, m_settings.showHiddenFiles(), [this, side, model, pathLabel, onDone, failedPath = path, viewGuard, keepName, keepRow, keepMarks](bool ok) {
        if (ok) {
            for (Panel& tab : panelTabs(side).tabs) {
                if (tab.model == model)
                    tab.driveBar->setCurrentPath(model->currentPath()); // the drive selector follows the panel
            }
        }
        if (ok && viewGuard) {
            int target = -1;
            for (int row = 0; row < model->rowCount() && !keepName.isEmpty(); ++row) {
                if (model->entryAt(row).name == keepName) {
                    target = row;
                    break;
                }
            }
            if (target < 0 && keepRow >= 0 && model->rowCount() > 0)
                target = qMin(keepRow, model->rowCount() - 1); // the item vanished (deleted/moved): stay near it
            if (target >= 0) {
                viewGuard->setCurrentIndex(model->index(target, 0));
                viewGuard->scrollTo(model->index(target, 0));
            }
            if (!keepMarks.isEmpty()) {
                for (int row = 0; row < model->rowCount(); ++row) {
                    if (keepMarks.contains(model->entryAt(row).name) && !model->entryAt(row).isParentDir)
                        model->setMarked(row, true);
                }
            }
        }
        if (ok) {
            pathLabel->setText(displayPathFor(model->currentPath()));
            // Chrome shared by the whole side (command line, terminal) only reflects
            // whichever tab is currently active -- skip it if the user has since switched
            // away from the tab that just finished navigating (or this reload was for a
            // background tab in the first place, e.g. an fs-watcher-triggered refresh).
            if (side == m_activeSide && panel(side).model == model) {
                m_commandLine->setPrompt(model->currentPath());
                m_terminalPanel->syncPath(model->currentPath());
            }
            m_settings.addToDirectoryHistory(side, model->currentPath());
            syncFsWatcher();
            updateTabLabel(side, model);
        }
        if (!ok) {
            // The folder couldn't be listed: the panel keeps showing the previous folder, so put its
            // path back in the header (it was replaced by "(cargando…)") and say why.
            pathLabel->setText(displayPathFor(model->currentPath()));
            statusBar()->showMessage(
                QFileInfo::exists(failedPath)
                    ? tr("No se puede abrir \"%1\": acceso denegado o la unidad no está lista.")
                          .arg(QDir::toNativeSeparators(failedPath))
                    : tr("No se puede abrir \"%1\": la carpeta ya no existe o no está disponible.")
                          .arg(QDir::toNativeSeparators(failedPath)),
                8000);
            QApplication::beep();
        }
        if (onDone)
            onDone(ok);
    });
}

void MainWindow::syncFsWatcher() {
    if (!m_fsWatcher)
        return;
    const QStringList watched = m_fsWatcher->directories();
    if (!watched.isEmpty())
        m_fsWatcher->removePaths(watched);
    // Watches every open tab on both sides, not just the active ones -- a background tab
    // should still auto-refresh when something external changes its directory.
    for (PanelSide side : { PanelSide::Left, PanelSide::Right }) {
        for (Panel& p : panelTabs(side).tabs) {
            const QString path = p.model->currentPath();
            // A path QFileSystemWatcher can't watch (e.g. some network shares don't support
            // OS-level change notifications) just means external changes there won't
            // auto-refresh -- addPath() returning false here isn't an error worth surfacing.
            if (!path.isEmpty() && !m_fsWatcher->directories().contains(path))
                m_fsWatcher->addPath(path);
        }
    }
}

void MainWindow::execute(CommandId command, PanelSide requestingSide) {
    switch (command) {
    case CommandId::SwitchPanel: {
        m_activeSide = core::otherPanel(m_activeSide);
        panel(m_activeSide).view->setFocus();
        break;
    }
    case CommandId::ToggleSelection: {
        Panel& p = panel(requestingSide);
        const int row = p.view->currentIndex().row();
        if (row < 0 || p.model->entryAt(row).isParentDir)
            break; // ".." can't be marked for a copy/move/delete -- there's nothing to act on
        p.model->toggleMarked(row);
        // Classic NC/Insert behavior: marking a file also advances the cursor, so
        // repeatedly tapping Insert/Space marks a run of files without moving separately.
        if (row + 1 < p.model->rowCount())
            p.view->setCurrentIndex(p.model->index(row + 1, 0));
        break;
    }
    case CommandId::EnterDirectory: {
        Panel& p = panel(requestingSide);
        const int row = p.view->currentIndex().row();
        if (row < 0)
            break;
        const QString path = QDir(p.model->currentPath()).filePath(p.model->entryAt(row).name);
        if (p.model->entryAt(row).isDir) {
            navigateTo(requestingSide, path);
        } else if (archiveKindOf(p.model->entryAt(row).name) == ArchiveKind::Zip
                   || (archiveKindOf(p.model->entryAt(row).name) == ArchiveKind::Tar && !systemTarPath().isEmpty())) {
            openArchiveAsFolder(requestingSide, path);
        } else if (isKnownImageExtension(QFileInfo(path).suffix())) {
            // A recognized image format opens in the built-in viewer (same one F3 uses)
            // instead of shelling out to whatever the OS has associated with it -- keeps
            // "double-click a photo to look at it" inside the app, like the text/hex
            // viewer already does for everything else F3 handles.
            ViewerDialog(path, this).exec();
        } else {
            // Anything else: open it with whatever the OS has associated with its type --
            // the exact "double-click a .pdf/.docx/.exe and it just opens" behavior every
            // native file manager (Explorer, Finder, Nautilus) provides.
            openFileWithDefaultApp(path, /*elevated=*/false);
        }
        break;
    }
    case CommandId::ParentDirectory: {
        QDir dir(panel(requestingSide).model->currentPath());
        if (dir.cdUp())
            navigateTo(requestingSide, dir.absolutePath());
        break;
    }
    case CommandId::RefreshPanel:
    case CommandId::RefreshAll: {
        // A full refresh: re-read the folder(s) (cursor and marks are kept -- see reloadPanel()), drop the
        // cached icons/thumbnails so changed ones show up, and re-poll the drives' free space.
        const QVector<PanelSide> sides = command == CommandId::RefreshAll ? QVector<PanelSide>{ PanelSide::Left, PanelSide::Right }
                                                                           : QVector<PanelSide>{ requestingSide };
        for (PanelSide s : sides) {
            for (Panel& tab : panelTabs(s).tabs)
                tab.delegate->clearCaches();
            navigateTo(s, panel(s).model->currentPath());
        }
        VolumeMonitor::instance().refreshNow();
        statusBar()->showMessage(tr("Actualizado."), 2500);
        break;
    }
    case CommandId::SelectLeftPanelLocation:
    case CommandId::SelectRightPanelLocation: {
        const PanelSide target =
            command == CommandId::SelectLeftPanelLocation ? PanelSide::Left : PanelSide::Right;
        const QString chosen = QFileDialog::getExistingDirectory(this, tr("Seleccionar carpeta"),
                                                                   panel(target).model->currentPath());
        if (!chosen.isEmpty())
            navigateTo(target, chosen);
        break;
    }
    case CommandId::CopySelected:
        startCopyOrMove(false);
        break;
    case CommandId::MoveSelected:
        startCopyOrMove(true);
        break;
    case CommandId::CreateDirectory:
        createDirectory();
        break;
    case CommandId::DeleteSelected:
        deleteSelected();
        break;
    case CommandId::FileProperties:
        openFileProperties();
        break;
    case CommandId::OpenHelp:
        openHelp();
        break;
    case CommandId::EditShortcuts:
        openShortcuts();
        break;
    case CommandId::ShowTransfers:
        if (m_transferQueue) {
            m_transferQueue->show();
            m_transferQueue->raise();
        } else {
            statusBar()->showMessage(tr("Todavía no hay transferencias."), 3000);
        }
        break;
    case CommandId::FindDuplicates:
        openDuplicates();
        break;
    case CommandId::QuickFilter:
        openQuickFilter();
        break;
    case CommandId::FindEmptyFolders:
        openEmptyFolders();
        break;
    case CommandId::CustomizeToolbar:
        customizeToolbar();
        break;
    case CommandId::CheckUpdates:
        checkForUpdates();
        break;
    case CommandId::CompressToArchive:
        compressSelectedToArchive();
        break;
    case CommandId::CompressToZip:
        compressSelected();
        break;
    case CommandId::ExtractHere:
        extractSelectedZip();
        break;
    case CommandId::Cancel:
        if (panel(m_activeSide).model->markedCount() > 0)
            panel(m_activeSide).model->clearMarks(); // Esc deselects first
        else if (m_activeJob)
            m_activeJob->cancel();
        break;
    case CommandId::SelectAll: {
        PanelTableModel* model = panel(m_activeSide).model;
        QVector<int> rows;
        for (int row = 0; row < model->rowCount(); ++row) {
            if (!model->entryAt(row).isParentDir)
                rows.append(row);
        }
        model->setMarkedRows(rows, true);
        break;
    }
    case CommandId::Quit:
        close();
        break;
    case CommandId::UserMenu:
        openUserMenu();
        break;
    case CommandId::PanelFontLarger:
    case CommandId::PanelFontSmaller:
    case CommandId::PanelFontReset: {
        const int delta = command == CommandId::PanelFontLarger ? m_settings.panelFontDelta() + 1
                          : command == CommandId::PanelFontSmaller ? m_settings.panelFontDelta() - 1 : 0;
        m_settings.setPanelFontDelta(delta);
        applyTheme();
        statusBar()->showMessage(tr("Tamaño de letra de los paneles: %1").arg(m_themeManager.current().monospaceFont.pointSize() + m_settings.panelFontDelta()), 2000);
        break;
    }
    case CommandId::ToggleFullScreen:
        if (isFullScreen())
            showNormal();
        else
            showFullScreen();
        break;
    case CommandId::JumpToDirectory:
        openJumpToDirectory();
        break;
    case CommandId::ViewFull:
        setViewMode(m_activeSide, 0);
        break;
    case CommandId::ViewMedium:
        setViewMode(m_activeSide, 1);
        break;
    case CommandId::ViewThumbnails:
        setViewMode(m_activeSide, 3);
        break;
    case CommandId::ViewBrief:
        setViewMode(m_activeSide, 2);
        break;
    case CommandId::CopyPath:
        copySelectedText(true);
        break;
    case CommandId::CopyName:
        copySelectedText(false);
        break;
    case CommandId::RemoteCopy:
        remoteCopy();
        break;
    case CommandId::SendToDevice:
        sendToDevice();
        break;
    case CommandId::SyncDirectories:
        syncDirectories();
        break;
    case CommandId::CompareDirectories:
        compareDirectories();
        break;
    case CommandId::CompareFiles:
        compareFiles();
        break;
    case CommandId::ComputeChecksum:
        computeChecksum();
        break;
    case CommandId::OpenOptions:
        openOptions();
        break;
    case CommandId::ToggleAppMenu:
        menuBar()->setVisible(!menuBar()->isVisible());
        if (menuBar()->isVisible())
            menuBar()->setFocus();
        break;
    case CommandId::OpenViewer:
        openViewer();
        break;
    case CommandId::OpenEditor:
        openEditor();
        break;
    case CommandId::SplitFile:
        splitFile();
        break;
    case CommandId::JoinFiles:
        joinFiles();
        break;
    case CommandId::Search:
        openSearch();
        break;
    case CommandId::Bookmarks:
        openBookmarks();
        break;
    case CommandId::MultiRename:
        openMultiRename();
        break;
    case CommandId::DiskUsageAnalyzer:
        openDiskUsageAnalyzer();
        break;
    case CommandId::OpenCommandPromptHere:
        openCommandPromptHere(false);
        break;
    case CommandId::OpenCommandPromptHereElevated:
        openCommandPromptHere(true);
        break;
    case CommandId::Redo:
        redoLastAction();
        break;
    case CommandId::Undo:
        undoLastAction();
        break;
    case CommandId::QuickView:
        m_quickViewOn = !m_quickViewOn;
        updateQuickView();
        break;
    case CommandId::ToggleTerminal:
        m_terminalPanel->setVisible(!m_terminalPanel->isVisible());
        if (m_terminalPanel->isVisible())
            m_terminalPanel->syncPath(panel(m_activeSide).model->currentPath());
        break;
    case CommandId::NewTab:
        // Starts the new tab at the requesting side's current directory -- the common
        // "duplicate this tab" expectation (matches browsers/terminals), rather than
        // resetting to the home directory.
        addTab(requestingSide, panel(requestingSide).model->currentPath());
        break;
    case CommandId::CloseTab:
        closeTab(requestingSide, panelTabs(requestingSide).activeIndex);
        break;
    case CommandId::NextTab:
    case CommandId::PreviousTab: {
        PanelTabs& t = panelTabs(requestingSide);
        if (t.tabs.size() <= 1)
            break;
        const int delta = command == CommandId::NextTab ? 1 : -1;
        const int next = (t.activeIndex + delta + t.tabs.size()) % t.tabs.size();
        t.tabBar->setCurrentIndex(next); // triggers onTabActivated() via currentChanged
        break;
    }
    case CommandId::NavigateBack:
        goBack(requestingSide);
        break;
    case CommandId::NavigateForward:
        goForward(requestingSide);
        break;
    case CommandId::OpenNetworkPath:
        openNetworkPath();
        break;
    case CommandId::ClipboardCopy:
        copyOrCutToClipboard(/*cut=*/false);
        break;
    case CommandId::ClipboardCut:
        copyOrCutToClipboard(/*cut=*/true);
        break;
    case CommandId::ClipboardPaste:
        pasteFromClipboard();
        break;
    case CommandId::QuickRename:
        quickRename();
        break;
    default:
        break; // MoveSelection* are handled natively by PanelTableView/QTableView.
    }
}

QVector<QString> MainWindow::selectedPaths(Panel& p) const {
    QVector<QString> paths;
    for (int row = 0; row < p.model->rowCount(); ++row) {
        if (p.model->isMarked(row) && !p.model->entryAt(row).isParentDir)
            paths.push_back(QDir(p.model->currentPath()).filePath(p.model->entryAt(row).name));
    }
    if (paths.isEmpty()) {
        const int row = p.view->currentIndex().row();
        if (row >= 0 && !p.model->entryAt(row).isParentDir)
            paths.push_back(QDir(p.model->currentPath()).filePath(p.model->entryAt(row).name));
    }
    return paths;
}

void MainWindow::startCopyOrMove(bool move) {
    Panel& source = panel(m_activeSide);
    Panel& destination = panel(core::otherPanel(m_activeSide));

    const QVector<QString> paths = selectedPaths(source);
    if (paths.isEmpty())
        return;

    const QString description =
        move ? tr("Mover %1 elemento(s) a %2").arg(paths.size()).arg(destination.model->currentPath())
             : tr("Copiar %1 elemento(s) a %2").arg(paths.size()).arg(destination.model->currentPath());
    startTransfer(paths, destination.model->currentPath(), move, core::otherPanel(m_activeSide), m_activeSide,
                  description);
}

void MainWindow::startTransfer(const QVector<QString>& requestedPaths, const QString& destinationDir, bool move,
                                core::PanelSide destinationSide, std::optional<core::PanelSide> sourceSide,
                                const QString& description,
                                std::optional<operations::OverwritePolicy> overwriteOverride) {
    // Copying/moving an item into the folder it already lives in would make source and
    // destination the same file; with an Overwrite policy that truncates the source itself.
    // Nothing useful can happen, so those items are dropped up front.
    QVector<QString> paths;
    int sameLocation = 0;
    for (const QString& p : requestedPaths) {
        const QFileInfo src(p);
        const QFileInfo dst(QDir(destinationDir).filePath(src.fileName()));
        if (dst.exists() && QFileInfo(src.canonicalFilePath()) == QFileInfo(dst.canonicalFilePath()))
            ++sameLocation;
        else
            paths.push_back(p);
    }
    if (sameLocation > 0)
        statusBar()->showMessage(tr("%1 elemento(s) omitido(s): origen y destino son la misma carpeta.").arg(sameLocation), 6000);
    if (paths.isEmpty())
        return;

    // Human-error guards, checked before anything is touched:
    if (!archivePathFor(destinationDir).isEmpty()) {
        QMessageBox::warning(this, move ? tr("Mover") : tr("Copiar"),
                              tr("El destino está dentro de un archivo comprimido abierto (copia de solo lectura): lo que pongas ahí se perdería al cerrar el programa."));
        return;
    }
    for (const QString& path : paths) {
        if (QFileInfo(path).isDir() && filesystem::isSameOrInside(destinationDir, path)) {
            QMessageBox::warning(this, move ? tr("Mover") : tr("Copiar"),
                                  tr("No puedes %1 la carpeta \"%2\" dentro de sí misma: se copiaría a sí misma sin fin hasta llenar el disco.")
                                      .arg(move ? tr("mover") : tr("copiar"), QFileInfo(path).fileName()));
            return;
        }
        if (move) {
            if (const QString reason = filesystem::protectedPathReason(path); !reason.isEmpty()) {
                QMessageBox::warning(this, tr("Mover"),
                                      tr("No se movió nada. \"%1\":\n\n%2").arg(QDir::toNativeSeparators(path), reason));
                return;
            }
        }
    }

    operations::CopyOptions options;
    if (const int configured = m_settings.copyThreadCount(); configured > 0)
        options.maxDegreeOfParallelism = configured;
    // 0 ("Automático") keeps CopyOptions' own default heuristic.
    const int configuredPolicy = m_settings.copyOverwritePolicy();
    if (overwriteOverride) {
        options.overwrite = *overwriteOverride; // e.g. Synchronize: "newer wins" must replace, whatever the user's default is
    } else if (configuredPolicy == settings::AppSettings::kCopyPolicyAsk) {
        // "Ya existe": look for collisions first and let the user compare and decide, instead of
        // silently skipping (which, for a move, also silently leaves the source in place).
        const auto scan = operations::findConflicts(QStringList(paths.begin(), paths.end()), destinationDir);
        options.overwrite = operations::OverwritePolicy::Skip; // nothing to resolve if there are no conflicts
        if (!scan.conflicts.isEmpty()) {
            ConflictDialog dialog(scan.conflicts, scan.truncated, move, this);
            if (dialog.exec() != QDialog::Accepted)
                return; // cancelled: nothing is copied, moved or deleted
            options.overwrite = dialog.chosenPolicy();
        }
    } else {
        options.overwrite = static_cast<operations::OverwritePolicy>(configuredPolicy);
    }
    options.moveAfterCopy = move;

    // Fast path for Mover: within one volume a move is just a rename -- instant whatever the size
    // (a 50 GB folder included) -- so there is nothing to copy, queue or delete. Only items whose
    // destination doesn't exist yet qualify (conflicts were already resolved above); anything
    // that can't be renamed (another volume, rename refused) falls through to the copy+delete job.
    if (move) {
        const QString destRoot = QStorageInfo(destinationDir).rootPath();
        QHash<QString, QString> rootOfFolder; // QStorageInfo is a slow syscall: ask once per source folder
        QVector<QString> remaining;
        QVector<QPair<QString, QString>> renamed;
        for (const QString& p : paths) {
            const QString dst = QDir(destinationDir).filePath(QFileInfo(p).fileName());
            const QString folder = QFileInfo(p).absolutePath();
            if (!rootOfFolder.contains(folder))
                rootOfFolder.insert(folder, QStorageInfo(folder).rootPath());
            if (!QFileInfo::exists(dst) && rootOfFolder.value(folder) == destRoot) {
                QDir().mkpath(destinationDir);
                std::error_code ec;
                std::filesystem::rename(std::filesystem::path(p.toStdWString()), std::filesystem::path(dst.toStdWString()), ec);
                if (!ec) {
                    renamed.push_back({ p, dst });
                    continue;
                }
            }
            remaining.push_back(p);
        }
        if (!renamed.isEmpty()) {
            operations::UndoAction undo;
            undo.kind = operations::UndoActionKind::Move;
            undo.pairs = renamed;
            undo.description = tr("Mover %1 elemento(s)").arg(renamed.size());
            m_undoManager.push(std::move(undo));
            updateUndoAction();
            statusBar()->showMessage(tr("%1 elemento(s) movido(s) al instante (mismo disco).").arg(renamed.size()), 5000);
            for (PanelSide side : { PanelSide::Left, PanelSide::Right })
                navigateTo(side, panel(side).model->currentPath());
        }
        if (remaining.isEmpty())
            return;
        paths = remaining;
    }

    // The selection has done its job: from here on the operation owns the list of items, so the source
    // panel is deselected (otherwise the next F5/F6/Delete would silently reuse a stale selection).
    if (sourceSide)
        panel(*sourceSide).model->clearMarks();

    auto* job = new operations::CopyJob(paths, destinationDir, options);
    m_activeJob = job;
    m_pendingJobIsMove[job] = move;
    // The side(s) to refresh are fixed at enqueue time rather than re-derived from
    // m_activeSide when the job finishes -- the user may well have switched panels/tabs
    // while a large transfer was still running.
    m_pendingJobDestinationSide[job] = destinationSide;
    m_pendingJobSourceSide[job] = sourceSide;

    // "Administrador de cola de transferencias": one shared, non-modal window for every
    // transfer (F5/F6, or a Ctrl+V paste) instead of a standalone dialog per operation --
    // lazily created on the first one, then reused (and re-shown/raised) for every one
    // after that. It owns starting the job (possibly after others already queued ahead of
    // it) and deleting it once finished; MainWindow only needs jobFinished for panel
    // refresh/undo. Connected exactly once (not per-call): a per-call lambda capturing
    // `move`/sides would go stale -- jobFinished can fire for a *later* job while an
    // *earlier* call's connection is still attached, since every transfer shares this one
    // signal (hence stashing per-job state in the QHash members above instead).
    if (!m_transferQueue) {
        m_transferQueue = new TransferQueueDialog(this);
        connect(m_transferQueue, &TransferQueueDialog::overwritePolicyChanged, this,
                [this](int policy) { m_settings.setCopyOverwritePolicy(policy); });
        connect(m_transferQueue, &TransferQueueDialog::jobFinished, this,
                [this](operations::CopyJob* finishedJob, const operations::CopyResult& result) {
                    const bool wasMove = m_pendingJobIsMove.take(finishedJob);
                    const PanelSide destSide = m_pendingJobDestinationSide.take(finishedJob);
                    const std::optional<PanelSide> srcSide = m_pendingJobSourceSide.take(finishedJob);

                    // A move can change the source side's own contents (files/directories
                    // removed), not just the destination's, so both need refreshing -- a
                    // plain copy only touches the destination.
                    navigateTo(destSide, panel(destSide).model->currentPath());
                    if (wasMove) {
                        if (srcSide.has_value()) {
                            if (*srcSide != destSide)
                                navigateTo(*srcSide, panel(*srcSide).model->currentPath());
                        } else {
                            // A clipboard paste's source isn't necessarily either visible
                            // panel (could be Explorer, or a RayoCommander tab that's since
                            // navigated elsewhere) -- refresh both defensively rather than
                            // risk leaving a stale, now-nonexistent row on screen somewhere.
                            for (PanelSide side : { PanelSide::Left, PanelSide::Right }) {
                                if (side != destSide)
                                    navigateTo(side, panel(side).model->currentPath());
                            }
                        }
                    }

                    if (!result.completedPairs.isEmpty()) {
                        operations::UndoAction undo;
                        undo.kind = wasMove ? operations::UndoActionKind::Move : operations::UndoActionKind::Copy;
                        undo.pairs = result.completedPairs;
                        undo.description = wasMove ? tr("Mover %1 elemento(s)").arg(result.completedPairs.size())
                                                    : tr("Copiar %1 elemento(s)").arg(result.completedPairs.size());
                        m_undoManager.push(std::move(undo));
                        updateUndoAction();
                    }
                });
    }

    m_transferQueue->setOverwritePolicy(m_settings.copyOverwritePolicy()); // in case Opciones changed it
    // "Reintentar" on the finished row: the same operation again, with the policy the user picks there.
    m_transferQueue->enqueue(job, description,
                             [this, paths, destinationDir, move, destinationSide, sourceSide, description](operations::OverwritePolicy policy) {
                                 startTransfer(paths, destinationDir, move, destinationSide, sourceSide,
                                               tr("%1 (reintento)").arg(description), policy);
                             },
                             /*canVerify=*/!move);
}

void MainWindow::copyOrCutToClipboard(bool cut) {
    const QVector<QString> paths = selectedPaths(panel(m_activeSide));
    if (paths.isEmpty())
        return;

    QList<QUrl> urls;
    urls.reserve(paths.size());
    for (const QString& path : paths)
        urls.push_back(QUrl::fromLocalFile(path));

    auto* mimeData = new QMimeData();
    mimeData->setUrls(urls);
#if defined(Q_OS_WIN)
    if (cut) {
        // "Preferred DropEffect": a public, documented Windows shell clipboard convention
        // (CFSTR_PREFERREDDROPEFFECT) every file manager already honors -- including
        // Explorer itself -- not a proprietary format belonging to any one app. Tells
        // whoever pastes (here, or in Explorer) to move instead of copy.
        QByteArray dropEffect(4, '\0');
        dropEffect[0] = 2; // DROPEFFECT_MOVE, little-endian DWORD
        mimeData->setData(QStringLiteral("Preferred DropEffect"), dropEffect);
    }
#else
    Q_UNUSED(cut); // no equivalent clipboard convention elsewhere -- paste always copies
#endif
    QGuiApplication::clipboard()->setMimeData(mimeData);
}

void MainWindow::pasteFromClipboard() {
    const QMimeData* mimeData = QGuiApplication::clipboard()->mimeData();
    if (!mimeData || !mimeData->hasUrls())
        return;

    QVector<QString> paths;
    for (const QUrl& url : mimeData->urls()) {
        if (url.isLocalFile())
            paths.push_back(url.toLocalFile());
    }
    if (paths.isEmpty())
        return;

    bool move = false;
#if defined(Q_OS_WIN)
    const QByteArray dropEffect = mimeData->data(QStringLiteral("Preferred DropEffect"));
    move = dropEffect.size() >= 1 && (dropEffect[0] & 0x2) != 0;
#endif

    Panel& destination = panel(m_activeSide);
    const QString description =
        move ? tr("Mover %1 elemento(s) a %2").arg(paths.size()).arg(destination.model->currentPath())
             : tr("Copiar %1 elemento(s) a %2").arg(paths.size()).arg(destination.model->currentPath());
    // No known source side -- see startTransfer()/the jobFinished handler for why that
    // matters for a move (defensive dual-refresh instead of a guess).
    startTransfer(paths, destination.model->currentPath(), move, m_activeSide, std::nullopt, description);
}

namespace {
// The edit box used to rename a file in place: Enter/clicking away apply, Esc cancels.
class InlineRenameEdit : public QLineEdit {
public:
    using QLineEdit::QLineEdit;
    std::function<void(bool)> onDone;

protected:
    void keyPressEvent(QKeyEvent* event) override {
        if (event->key() == Qt::Key_Escape) {
            finish(false);
            return;
        }
        if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
            finish(true);
            return;
        }
        QLineEdit::keyPressEvent(event);
    }
    void focusOutEvent(QFocusEvent* event) override {
        QLineEdit::focusOutEvent(event);
        finish(true);
    }

private:
    void finish(bool commit) {
        if (m_done)
            return;
        m_done = true;
        if (onDone)
            onDone(commit);
    }
    bool m_done = false;
};
} // namespace

void MainWindow::quickRename() {
    Panel& p = panel(m_activeSide);
    // As in Explorer: F2 with several items marked renames them as a batch.
    int marked = 0;
    for (int row = 0; row < p.model->rowCount() && marked < 2; ++row)
        marked += p.model->isMarked(row) ? 1 : 0;
    if (marked > 1) {
        openMultiRename();
        return;
    }
    const int row = p.view->currentIndex().row();
    if (row < 0 || p.model->entryAt(row).isParentDir)
        return;

    const QString oldName = p.model->entryAt(row).name;
    const PanelSide side = m_activeSide;
    const QRect cell = p.view->visualRect(p.model->index(row, PanelTableModel::NameColumn));
    if (!cell.isValid())
        return;

    // Rename in place, as Explorer does: an edit box over the name (without its extension selected), Enter
    // applies, Esc cancels, clicking elsewhere applies.
    auto* edit = new InlineRenameEdit(p.view->viewport());
    edit->setText(oldName);
    QFont font = m_themeManager.current().monospaceFont;
    if (font.pointSize() > 0)
        font.setPointSize(qBound(7, font.pointSize() + m_settings.panelFontDelta(), 24));
    edit->setFont(font);
    const Theme& theme = m_themeManager.current();
    edit->setStyleSheet(QStringLiteral("QLineEdit { background-color: %1; color: %2; border: 1px solid %3; selection-background-color: %3; selection-color: %4; }")
                            .arg(theme.panelBackground.name(), theme.panelForeground.name(), theme.activePanelBorder.name(), theme.selectionForeground.name()));
    const int left = cell.left() + (theme.showIcons ? 22 : 2);
    const int width = qMax(220, qMin(cell.right() - left, p.view->viewport()->width() - left));
    edit->setGeometry(left, cell.top(), qMin(width, qMax(120, p.view->viewport()->width() - left)), qMax(cell.height(), edit->sizeHint().height()));
    const bool isDir = p.model->entryAt(row).isDir;
    const int baseLength = isDir ? oldName.size() : QFileInfo(oldName).completeBaseName().size();
    edit->show();
    edit->setFocus();
    edit->setSelection(0, baseLength > 0 ? baseLength : oldName.size());
    // The tab can change while the box is open: remember which folder this rename belongs to.
    const QString folder = p.model->currentPath();
    edit->onDone = [this, side, oldName, edit, folder](bool commit) {
        const QString newName = edit->text();
        edit->deleteLater();
        panel(side).view->setFocus();
        if (commit && !newName.isEmpty() && newName != oldName && panel(side).model->currentPath() == folder)
            commitRename(side, oldName, newName);
    };
}

void MainWindow::commitRename(PanelSide side, const QString& oldName, const QString& newName) {
    Panel& p = panel(side);
    const QDir dir(p.model->currentPath());
    const QString oldPath = dir.filePath(oldName);
    const QString newPath = dir.filePath(newName);
    if (!archivePathFor(p.model->currentPath()).isEmpty()) {
        QMessageBox::warning(this, tr("Renombrar"),
                              tr("Estás dentro de un archivo comprimido abierto (copia de solo lectura): los cambios no se guardarían en el archivo."));
        return;
    }
    if (const QString reason = filesystem::invalidNameReason(newName); !reason.isEmpty()) {
        QMessageBox::warning(this, tr("Renombrar"), tr("\"%1\" no es un nombre válido.\n\n%2").arg(newName, reason));
        return;
    }
    if (const QString reason = filesystem::protectedPathReason(oldPath); !reason.isEmpty()) {
        QMessageBox::warning(this, tr("Renombrar"), tr("No se puede renombrar \"%1\".\n\n%2").arg(oldName, reason));
        return;
    }
    // "a.txt" -> "A.txt" only changes the case: on Windows that is the *same* file, not a clash.
    const bool caseOnlyChange = newName.compare(oldName, Qt::CaseInsensitive) == 0;
    if (QFileInfo::exists(newPath) && !caseOnlyChange) {
        QMessageBox::warning(this, tr("Renombrar"), tr("Ya existe un elemento llamado \"%1\".").arg(newName));
        return;
    }
    if (!QFile::rename(oldPath, newPath)) {
        const QString reason = filesystem::explainFileFailure(oldPath, filesystem::FileAccess::Delete, QString());
        QMessageBox::warning(this, tr("Renombrar"),
                              tr("No se pudo renombrar \"%1\".").arg(oldName) + (reason.isEmpty() ? QString() : QStringLiteral("\n\n") + reason));
        return;
    }

    operations::UndoAction undo;
    undo.kind = operations::UndoActionKind::Rename;
    undo.pairs = { { oldPath, newPath } };
    undo.description = tr("Renombrar \"%1\"").arg(oldName);
    m_undoManager.push(std::move(undo));
    updateUndoAction();

    navigateTo(side, p.model->currentPath());
}

void MainWindow::createDirectory() {
    Panel& p = panel(m_activeSide);
    bool ok = false;
    const QString name =
        QInputDialog::getText(this, tr("Crear directorio"), tr("Nombre:"), QLineEdit::Normal, QString(), &ok);
    if (!ok || name.isEmpty())
        return;

    if (!archivePathFor(p.model->currentPath()).isEmpty()) {
        QMessageBox::warning(this, tr("Crear directorio"),
                              tr("Estás dentro de un archivo comprimido abierto (copia de solo lectura): la carpeta no se guardaría en el archivo."));
        return;
    }
    if (const QString reason = filesystem::invalidRelativePathReason(name); !reason.isEmpty()) {
        QMessageBox::warning(this, tr("Crear directorio"), tr("\"%1\" no es un nombre válido.\n\n%2").arg(name, reason));
        return;
    }
    if (QFileInfo::exists(QDir(p.model->currentPath()).filePath(name))) {
        QMessageBox::warning(this, tr("Crear directorio"), tr("Ya existe un elemento llamado \"%1\".").arg(name));
        return;
    }
    if (!QDir(p.model->currentPath()).mkpath(name)) {
        const QString reason = filesystem::explainFileFailure(QDir(p.model->currentPath()).filePath(name),
                                                              filesystem::FileAccess::Write, QString());
        QMessageBox::warning(this, tr("Crear directorio"),
                              tr("No se pudo crear \"%1\".").arg(name) + (reason.isEmpty() ? QString() : QStringLiteral("\n\n") + reason));
        return;
    }

    // mkpath() may have created several nested levels at once (e.g. "a/b/c"); undo only
    // removes the top one we were actually asked for, and only while it's still empty --
    // good enough for the common case without tracking every intermediate level created.
    operations::UndoAction undo;
    undo.kind = operations::UndoActionKind::CreateDirectory;
    undo.pairs = { { QDir(p.model->currentPath()).filePath(name), QString() } };
    undo.description = tr("Crear directorio \"%1\"").arg(name);
    m_undoManager.push(std::move(undo));
    updateUndoAction();

    navigateTo(m_activeSide, p.model->currentPath());
}

void MainWindow::deleteSelected() {
    Panel& p = panel(m_activeSide);

    // Gathered by row (not just selectedPaths()) so each one can be checked against its
    // own DirectoryEntry::isSystem -- a Windows system-protected file is never sent to
    // the trash through this app, full stop; see the Theme::systemForeground coloring
    // for the visual side of the same distinction.
    QVector<int> rows;
    for (int row = 0; row < p.model->rowCount(); ++row) {
        if (p.model->isMarked(row) && !p.model->entryAt(row).isParentDir)
            rows.push_back(row);
    }
    if (rows.isEmpty()) {
        const int row = p.view->currentIndex().row();
        // ".." must never reach moveToTrash() below: entry.name == ".." resolves via
        // QDir::filePath() to the *parent* directory itself -- sending that to the trash
        // would be catastrophic, not a harmless no-op, if this guard were missing.
        if (row >= 0 && !p.model->entryAt(row).isParentDir)
            rows.push_back(row);
    }
    if (rows.isEmpty())
        return;

    QStringList blockedNames;
    QVector<QString> paths;
    for (int row : rows) {
        const auto& entry = p.model->entryAt(row);
        if (entry.isSystem) {
            blockedNames << entry.name;
            continue;
        }
        paths.push_back(QDir(p.model->currentPath()).filePath(entry.name));
    }

    if (!blockedNames.isEmpty()) {
        QMessageBox::warning(this, tr("Borrar"),
                              tr("%1 archivo(s) de sistema protegido(s) no se pueden borrar desde aquí: %2")
                                  .arg(blockedNames.size())
                                  .arg(blockedNames.join(QStringLiteral(", "))));
    }
    if (paths.isEmpty())
        return;

    if (!archivePathFor(p.model->currentPath()).isEmpty()) {
        QMessageBox::warning(this, tr("Borrar"),
                              tr("Estás dentro de un archivo comprimido abierto (copia de solo lectura): borrar aquí no cambiaría el archivo original."));
        return;
    }
    for (const QString& path : paths) {
        if (const QString reason = filesystem::protectedPathReason(path); !reason.isEmpty()) {
            QMessageBox::warning(this, tr("Borrar"),
                                  tr("No se borró nada. \"%1\":\n\n%2").arg(QDir::toNativeSeparators(path), reason));
            return;
        }
    }
    // Spell out *what* is about to go to the bin (the first few names) -- a bare count makes it too easy to
    // confirm a selection you didn't mean -- and warn harder, defaulting to "No", inside system folders.
    QStringList preview;
    for (int i = 0; i < paths.size() && i < 6; ++i)
        preview << QStringLiteral("  • ") + QFileInfo(paths.at(i)).fileName();
    if (paths.size() > 6)
        preview << tr("  … y %1 más").arg(paths.size() - 6);
    bool inSystemArea = false;
    for (const QString& path : paths)
        inSystemArea = inSystemArea || filesystem::isInsideSystemArea(path);
    QString question = tr("¿Enviar %1 elemento(s) a la papelera?").arg(paths.size()) + QStringLiteral("\n\n") + preview.join(QStringLiteral("\n"));
    if (inSystemArea)
        question += tr("\n\n⚠ Esto está dentro de una carpeta del sistema o de programas instalados: borrarlo puede romper Windows o alguna aplicación.");
    const auto answer = QMessageBox::question(this, tr("Borrar"), question, QMessageBox::Yes | QMessageBox::No,
                                              inSystemArea ? QMessageBox::No : QMessageBox::Yes);
    if (answer != QMessageBox::Yes)
        return;

    QStringList failed;
    operations::UndoAction undo;
    undo.kind = operations::UndoActionKind::Delete;
    for (const QString& path : paths) {
        QString pathInTrash; // filled on Linux/macOS; on Windows the Recycle Bin is searched by name instead
        if (QFile::moveToTrash(path, &pathInTrash))
            undo.pairs.push_back({ path, pathInTrash });
        else {
            const QString reason = filesystem::explainFileFailure(path, filesystem::FileAccess::Delete, QString());
            failed << (QFileInfo(path).fileName() + (reason.isEmpty() ? QString() : QStringLiteral(" — ") + reason));
        }
    }
    if (!undo.pairs.isEmpty()) {
        undo.description = tr("Borrar %1 elemento(s)").arg(undo.pairs.size());
        m_undoManager.push(std::move(undo));
        updateUndoAction();
    }
    if (!failed.isEmpty()) {
        QMessageBox::warning(this, tr("Borrar"),
                              tr("No se pudo enviar a la papelera:\n\n%1").arg(failed.join(QStringLiteral("\n"))));
    }
    navigateTo(m_activeSide, p.model->currentPath());
}

void MainWindow::openUserMenu() {
    UserMenuDialog dialog(m_settings, panel(m_activeSide).model->currentPath(), this);
    dialog.exec();
}

void MainWindow::openJumpToDirectory() {
    NcdDialog dialog(m_settings.directoryHistory(m_activeSide), this);
    if (dialog.exec() == QDialog::Accepted)
        navigateTo(m_activeSide, dialog.chosenPath());
}

void MainWindow::openNetworkPath() {
    bool ok = false;
    const QString path = QInputDialog::getText(
        this, tr("Abrir ruta de red"), tr("Ruta UNC (\\\\servidor\\recurso):"), QLineEdit::Normal, QString(), &ok);
    if (!ok || path.trimmed().isEmpty())
        return;
    // Reuses the exact same UNC handling the command line already offers (accepting it
    // typed directly, or as "cd \\servidor\recurso") -- this menu entry only exists to
    // make that capability discoverable without having to already know it's there.
    if (!tryNavigateFromInput(m_activeSide, path)) {
        QMessageBox::warning(this, tr("Abrir ruta de red"),
                              tr("No se pudo acceder a \"%1\". Verifica que el servidor y el recurso "
                                 "compartido existan y que tengas permiso para acceder.")
                                  .arg(path));
    }
}

void MainWindow::applyViewMode(Panel& p, PanelSide side) {
    const int mode = m_settings.viewMode(side);
    p.table->setColumnHidden(PanelTableModel::ExtensionColumn, mode != 0);
    p.table->setColumnHidden(PanelTableModel::AttributesColumn, mode != 0);
    p.table->setColumnHidden(PanelTableModel::SizeColumn, mode == 2);
    p.table->setColumnHidden(PanelTableModel::ModifiedColumn, mode == 2);
    p.table->fitNameColumn();
    // "Miniaturas": same columns as Media, but tall rows with a thumbnail/large icon in the Name cell.
    p.delegate->setThumbnails(mode == 3);
    const int rowHeight = p.delegate->sizeHint(QStyleOptionViewItem(), QModelIndex()).height();
    p.table->verticalHeader()->setDefaultSectionSize(rowHeight);
    p.brief->setCellSize(m_settings.compactPanels() ? 190 : 230, rowHeight);

    // "Breve" swaps the table for the multi-column list of names. Same model and the same selection model,
    // so the cursor, the marks and every command carry over untouched; only the widget on screen changes.
    QAbstractItemView* wanted = mode == 2 ? static_cast<QAbstractItemView*>(p.brief) : static_cast<QAbstractItemView*>(p.table);
    if (p.view != wanted) {
        const bool hadFocus = p.view->hasFocus();
        p.view = wanted;
        p.views->setCurrentWidget(mode == 2 ? static_cast<QWidget*>(p.brief) : static_cast<QWidget*>(p.table));
        if (hadFocus)
            p.view->setFocus();
        p.view->scrollTo(p.view->currentIndex());
    }
    p.table->viewport()->update();
    p.brief->viewport()->update();
}

void MainWindow::setViewMode(PanelSide side, int mode) {
    m_settings.setViewMode(side, mode);
    for (Panel& p : panelTabs(side).tabs)
        applyViewMode(p, side);
}

void MainWindow::copySelectedText(bool fullPath) {
    Panel& p = panel(m_activeSide);
    const QVector<QString> paths = selectedPaths(p);
    if (paths.isEmpty())
        return;
    QStringList lines;
    for (const QString& path : paths)
        lines << (fullPath ? QDir::toNativeSeparators(path) : QFileInfo(path).fileName());
    QGuiApplication::clipboard()->setText(lines.join(QLatin1Char('\n')));
    statusBar()->showMessage(fullPath ? tr("Ruta copiada al portapapeles (%1 elemento(s))").arg(lines.size())
                                      : tr("Nombre copiado al portapapeles (%1 elemento(s))").arg(lines.size()),
                             4000);
}

void MainWindow::remoteCopy() {
    Panel& p = panel(m_activeSide);
    const QVector<QString> selected = selectedPaths(p);
    RemoteCopyDialog dialog(p.model->currentPath(), QStringList(selected.begin(), selected.end()), this);
    dialog.exec();
    navigateTo(m_activeSide, p.model->currentPath()); // pick up anything just downloaded
}

void MainWindow::sendToDevice() {
    const QVector<QString> selected = selectedPaths(panel(m_activeSide));
    if (selected.isEmpty()) {
        statusBar()->showMessage(tr("Marca los archivos o carpetas que quieres enviar a otro equipo."), 5000);
        return;
    }
    SendToDeviceDialog dialog(m_share, QStringList(selected.begin(), selected.end()), this);
    dialog.exec();
}

void MainWindow::chooseReceiveFolder() {
    const QString dir = QFileDialog::getExistingDirectory(this, tr("Carpeta donde guardar lo que recibas"),
                                                          m_share->store().receiveDirectory());
    if (!dir.isEmpty())
        m_share->store().setReceiveDirectory(dir);
}

void MainWindow::syncDirectories() {
    const QString leftPath = panel(PanelSide::Left).model->currentPath();
    const QString rightPath = panel(PanelSide::Right).model->currentPath();
    if (leftPath.isEmpty() || rightPath.isEmpty() || QDir(leftPath) == QDir(rightPath))
        return;

    SyncDirsDialog dialog(leftPath, rightPath, this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    for (const auto& t : dialog.transfers()) {
        const PanelSide dest = t.toRight ? PanelSide::Right : PanelSide::Left;
        startTransfer(QVector<QString>(t.sources.begin(), t.sources.end()), t.destinationDir, false, dest,
                      core::otherPanel(dest), tr("Sincronizar (%1 archivo(s))").arg(t.sources.size()),
                      operations::OverwritePolicy::Overwrite);
    }
}

void MainWindow::compareDirectories() {
    struct Info {
        qint64 size;
        QDateTime modified;
    };

    auto buildInfo = [](Panel& p) {
        QHash<QString, Info> map;
        for (int i = 0; i < p.model->rowCount(); ++i) {
            const auto& entry = p.model->entryAt(i);
            if (!entry.isDir)
                map.insert(entry.name, { entry.sizeBytes, entry.modified });
        }
        return map;
    };

    Panel& left = panel(PanelSide::Left);
    Panel& right = panel(PanelSide::Right);

    const QHash<QString, Info> leftInfo = buildInfo(left);
    const QHash<QString, Info> rightInfo = buildInfo(right);

    left.model->clearMarks();
    right.model->clearMarks();

    int diffCount = 0;
    for (int i = 0; i < left.model->rowCount(); ++i) {
        const auto& entry = left.model->entryAt(i);
        if (entry.isDir)
            continue;
        const auto it = rightInfo.constFind(entry.name);
        if (it == rightInfo.constEnd() || it->size != entry.sizeBytes || it->modified != entry.modified) {
            left.model->setMarked(i, true);
            ++diffCount;
        }
    }
    for (int i = 0; i < right.model->rowCount(); ++i) {
        const auto& entry = right.model->entryAt(i);
        if (entry.isDir)
            continue;
        const auto it = leftInfo.constFind(entry.name);
        if (it == leftInfo.constEnd() || it->size != entry.sizeBytes || it->modified != entry.modified)
            right.model->setMarked(i, true);
    }

    QMessageBox::information(this, tr("Comparar directorios"),
                              tr("%1 archivo(s) distinto(s) o faltante(s), marcados en ambos paneles.")
                                  .arg(diffCount));
}

void MainWindow::compareFiles() {
    Panel& left = panel(PanelSide::Left);
    Panel& right = panel(PanelSide::Right);
    const int leftRow = left.view->currentIndex().row();
    const int rightRow = right.view->currentIndex().row();
    if (leftRow < 0 || rightRow < 0 || left.model->entryAt(leftRow).isDir
        || right.model->entryAt(rightRow).isDir) {
        QMessageBox::warning(this, tr("Comparar archivos"), tr("Selecciona un archivo en cada panel."));
        return;
    }

    QFile a(QDir(left.model->currentPath()).filePath(left.model->entryAt(leftRow).name));
    QFile b(QDir(right.model->currentPath()).filePath(right.model->entryAt(rightRow).name));
    if (!a.open(QIODevice::ReadOnly) || !b.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(this, tr("Comparar archivos"), tr("No se pudieron abrir los archivos."));
        return;
    }
    if (a.size() != b.size()) {
        QMessageBox::information(
            this, tr("Comparar archivos"),
            tr("Los archivos difieren: tamaños distintos (%1 y %2 bytes).").arg(a.size()).arg(b.size()));
        return;
    }

    constexpr qint64 chunkSize = 1024 * 1024;
    qint64 offset = 0;
    while (!a.atEnd()) {
        const QByteArray chunkA = a.read(chunkSize);
        const QByteArray chunkB = b.read(chunkSize);
        if (chunkA != chunkB) {
            int firstDiff = 0;
            const int n = std::min(chunkA.size(), chunkB.size());
            while (firstDiff < n && chunkA[firstDiff] == chunkB[firstDiff])
                ++firstDiff;
            QMessageBox::information(this, tr("Comparar archivos"),
                                      tr("Los archivos difieren a partir del byte %1.").arg(offset + firstDiff));
            return;
        }
        offset += chunkA.size();
    }

    QMessageBox::information(this, tr("Comparar archivos"), tr("Los archivos son idénticos."));
}

void MainWindow::computeChecksum() {
    Panel& p = panel(m_activeSide);
    const int row = p.view->currentIndex().row();
    if (row < 0 || p.model->entryAt(row).isDir) {
        QMessageBox::warning(this, tr("Sumas de verificación"), tr("Selecciona un archivo."));
        return;
    }

    QFile file(QDir(p.model->currentPath()).filePath(p.model->entryAt(row).name));
    if (!file.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(this, tr("Sumas de verificación"), tr("No se pudo abrir el archivo."));
        return;
    }

    QCryptographicHash md5(QCryptographicHash::Md5);
    QCryptographicHash sha256(QCryptographicHash::Sha256);
    while (!file.atEnd()) {
        const QByteArray chunk = file.read(1024 * 1024);
        md5.addData(chunk);
        sha256.addData(chunk);
    }

    QMessageBox::information(this, tr("Sumas de verificación"),
                              tr("%1\n\nMD5:\n%2\n\nSHA-256:\n%3")
                                  .arg(p.model->entryAt(row).name)
                                  .arg(QString::fromLatin1(md5.result().toHex()))
                                  .arg(QString::fromLatin1(sha256.result().toHex())));
}

void MainWindow::openOptions() {
    OptionsDialog dialog(m_settings, this);
    connect(&dialog, &OptionsDialog::themeChanged, this,
            [this](const QString& id) { m_themeManager.setTheme(themeById(id)); });
    connect(&dialog, &OptionsDialog::languageChanged, this,
            [this](const QString& id) { m_translationManager.setLanguage(id); });
    connect(&dialog, &OptionsDialog::showHiddenFilesChanged, this, [this](bool) {
        navigateTo(PanelSide::Left, panel(PanelSide::Left).model->currentPath());
        navigateTo(PanelSide::Right, panel(PanelSide::Right).model->currentPath());
    });
    connect(&dialog, &OptionsDialog::compactPanelsChanged, this, [this](bool) { applyTheme(); });
    dialog.exec();
}

void MainWindow::openViewer() {
    Panel& p = panel(m_activeSide);
    const int row = p.view->currentIndex().row();
    if (row < 0 || p.model->entryAt(row).isDir) {
        QMessageBox::warning(this, tr("Ver"), tr("Selecciona un archivo."));
        return;
    }
    ViewerDialog dialog(QDir(p.model->currentPath()).filePath(p.model->entryAt(row).name), this);
    dialog.exec();
}

void MainWindow::openEditor() {
    Panel& p = panel(m_activeSide);
    const int row = p.view->currentIndex().row();
    if (row < 0 || p.model->entryAt(row).isDir) {
        QMessageBox::warning(this, tr("Editar"), tr("Selecciona un archivo."));
        return;
    }
    EditorDialog dialog(QDir(p.model->currentPath()).filePath(p.model->entryAt(row).name), this);
    dialog.exec();
}

void MainWindow::splitFile() {
    Panel& p = panel(m_activeSide);
    const int row = p.view->currentIndex().row();
    if (row < 0 || p.model->entryAt(row).isDir) {
        QMessageBox::warning(this, tr("Dividir archivo"), tr("Selecciona un archivo."));
        return;
    }
    const QString path = QDir(p.model->currentPath()).filePath(p.model->entryAt(row).name);

    bool ok = false;
    const int chunkMb = QInputDialog::getInt(this, tr("Dividir archivo"), tr("Tamaño de cada parte (MB):"), 10, 1,
                                              4096, 1, &ok);
    if (!ok)
        return;

    QFile source(path);
    if (!source.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(this, tr("Dividir archivo"),
                              tr("No se pudo abrir el archivo.") + QStringLiteral("\n\n")
                                  + filesystem::explainFileFailure(path, filesystem::FileAccess::Read, QString()));
        return;
    }

    const qint64 chunkSize = static_cast<qint64>(chunkMb) * 1024 * 1024;
    constexpr qint64 bufferSize = 1024 * 1024;
    int partIndex = 0;

    while (!source.atEnd()) {
        ++partIndex;
        QFile part(QStringLiteral("%1.%2").arg(path).arg(partIndex, 3, 10, QLatin1Char('0')));
        if (!part.open(QIODevice::WriteOnly)) {
            QMessageBox::warning(this, tr("Dividir archivo"),
                                  tr("No se pudo crear la parte %1.").arg(partIndex) + QStringLiteral("\n\n")
                                      + filesystem::explainFileFailure(part.fileName(), filesystem::FileAccess::Write, QString()));
            return;
        }
        qint64 written = 0;
        while (written < chunkSize && !source.atEnd()) {
            const QByteArray buffer = source.read(std::min(chunkSize - written, bufferSize));
            if (part.write(buffer) != buffer.size()) {
                // Typically a full disk: stop instead of leaving a silently truncated part behind.
                const QString partPath = part.fileName();
                part.close();
                QFile::remove(partPath);
                QMessageBox::warning(this, tr("Dividir archivo"),
                                      tr("Se interrumpió al escribir la parte %1.").arg(partIndex) + QStringLiteral("\n\n")
                                          + filesystem::explainFileFailure(partPath, filesystem::FileAccess::Write,
                                                                          tr("Comprueba que hay espacio libre en el disco.")));
                return;
            }
            written += buffer.size();
        }
        QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
    }

    QMessageBox::information(this, tr("Dividir archivo"), tr("Archivo dividido en %1 parte(s).").arg(partIndex));
    navigateTo(m_activeSide, p.model->currentPath());
}

void MainWindow::joinFiles() {
    Panel& p = panel(m_activeSide);
    const int row = p.view->currentIndex().row();
    if (row < 0 || p.model->entryAt(row).isDir) {
        QMessageBox::warning(this, tr("Unir archivos"), tr("Selecciona la primera parte (ej: archivo.zip.001)."));
        return;
    }

    const QFileInfo info(p.model->entryAt(row).name);
    static const QRegularExpression partSuffix(QStringLiteral("^\\d{3}$"));
    if (!partSuffix.match(info.suffix()).hasMatch()) {
        QMessageBox::warning(this, tr("Unir archivos"),
                              tr("Selecciona la primera parte de una serie dividida (termina en .001)."));
        return;
    }

    const QString baseName = info.completeBaseName();
    QDir dir(p.model->currentPath());

    QStringList parts;
    for (int n = 1;; ++n) {
        const QString partName = QStringLiteral("%1.%2").arg(baseName).arg(n, 3, 10, QLatin1Char('0'));
        if (!dir.exists(partName))
            break;
        parts << partName;
    }
    if (parts.isEmpty())
        return;

    const QString outputPath = dir.filePath(baseName);
    if (QFile::exists(outputPath)
        && QMessageBox::question(this, tr("Unir archivos"), tr("%1 ya existe. ¿Sobrescribir?").arg(baseName))
            != QMessageBox::Yes) {
        return;
    }

    QFile output(outputPath);
    if (!output.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        QMessageBox::warning(this, tr("Unir archivos"),
                              tr("No se pudo crear %1.").arg(baseName) + QStringLiteral("\n\n")
                                  + filesystem::explainFileFailure(outputPath, filesystem::FileAccess::Write, QString()));
        return;
    }

    constexpr qint64 bufferSize = 1024 * 1024;
    for (const QString& partName : parts) {
        QFile part(dir.filePath(partName));
        if (!part.open(QIODevice::ReadOnly)) {
            // Skipping a part would silently produce a corrupt file -- stop and say which one.
            output.close();
            QFile::remove(outputPath);
            QMessageBox::warning(this, tr("Unir archivos"),
                                  tr("No se pudo leer la parte \"%1\"; no se creó el archivo unido.").arg(partName)
                                      + QStringLiteral("\n\n")
                                      + filesystem::explainFileFailure(part.fileName(), filesystem::FileAccess::Read, QString()));
            return;
        }
        while (!part.atEnd()) {
            const QByteArray chunk = part.read(bufferSize);
            if (output.write(chunk) != chunk.size()) {
                const QString reason = filesystem::explainFileFailure(outputPath, filesystem::FileAccess::Write,
                                                                      tr("Comprueba que hay espacio libre en el disco."));
                output.close();
                QFile::remove(outputPath);
                QMessageBox::warning(this, tr("Unir archivos"), tr("Se interrumpió al escribir el archivo unido.") + QStringLiteral("\n\n") + reason);
                return;
            }
            QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
        }
    }

    QMessageBox::information(this, tr("Unir archivos"), tr("%1 parte(s) unidas en %2.").arg(parts.size()).arg(baseName));
    navigateTo(m_activeSide, p.model->currentPath());
}

void MainWindow::compressSelected() {
    Panel& p = panel(m_activeSide);
    const QVector<QString> paths = selectedPaths(p);
    if (paths.isEmpty())
        return;

    const QString defaultName =
        paths.size() == 1 ? QFileInfo(paths.first()).completeBaseName() : QFileInfo(p.model->currentPath()).fileName();
    bool ok = false;
    const QString name = QInputDialog::getText(this, tr("Comprimir a ZIP"), tr("Nombre del archivo .zip:"),
                                                 QLineEdit::Normal,
                                                 (defaultName.isEmpty() ? QStringLiteral("archivo") : defaultName)
                                                     + QStringLiteral(".zip"),
                                                 &ok);
    if (!ok || name.trimmed().isEmpty())
        return;

    const QString zipPath = QDir(p.model->currentPath()).filePath(name);
    if (QFile::exists(zipPath)
        && QMessageBox::question(this, tr("Comprimir a ZIP"), tr("%1 ya existe. ¿Sobrescribir?").arg(name))
            != QMessageBox::Yes) {
        return;
    }

    QProgressDialog progress(tr("Comprimiendo..."), tr("Cancelar"), 0, 100, this);
    progress.setWindowModality(Qt::WindowModal);
    progress.setMinimumDuration(0);
    progress.setAutoClose(true);

    QString error;
    const bool success = compressToZip(zipPath, paths, m_settings.compressionLevel(), &error,
                                        [&progress](int current, int total) {
                                            progress.setMaximum(total);
                                            progress.setValue(current);
                                            return !progress.wasCanceled();
                                        });

    if (!success && !error.isEmpty())
        QMessageBox::warning(this, tr("Comprimir a ZIP"), error);
    navigateTo(m_activeSide, p.model->currentPath());
}

// 7z / tar.gz through the system tar (bsdtar). Runs asynchronously; the name is validated like any other.
void MainWindow::compressSelectedToArchive() {
    Panel& p = panel(m_activeSide);
    const QVector<QString> paths = selectedPaths(p);
    if (paths.isEmpty())
        return;
    const QString title = tr("Comprimir a 7z / tar.gz");
    if (!archivePathFor(p.model->currentPath()).isEmpty()) {
        QMessageBox::warning(this, title,
                              tr("Estás dentro de un archivo comprimido abierto (copia de solo lectura): el archivo creado aquí se perdería al cerrar el programa."));
        return;
    }
    const QString tar = systemTarPath();
    if (tar.isEmpty()) {
        QMessageBox::warning(this, title, tr("No se encontró la herramienta \"tar\" del sistema, necesaria para este formato."));
        return;
    }

    // GNU tar (Linux) cannot write 7z; only bsdtar (Windows/macOS) can.
    QProcess probe;
    probe.start(tar, {QStringLiteral("--version")});
    probe.waitForFinished(3000);
    const bool gnuTar = QString::fromLocal8Bit(probe.readAllStandardOutput()).contains(QLatin1String("GNU tar"));
    QStringList formats{QStringLiteral("tar.gz")};
    if (!gnuTar)
        formats.prepend(QStringLiteral("7z"));

    bool ok = false;
    const QString choice = QInputDialog::getItem(this, title, tr("Formato:"), formats, 0, false, &ok);
    if (!ok)
        return;
    const operations::ArchiveFormat format =
        choice == QLatin1String("7z") ? operations::ArchiveFormat::SevenZip : operations::ArchiveFormat::TarGz;

    const QString defaultName =
        paths.size() == 1 ? QFileInfo(paths.first()).completeBaseName() : QFileInfo(p.model->currentPath()).fileName();
    const QString name = QInputDialog::getText(this, title, tr("Nombre del archivo %1:").arg(operations::archiveExtension(format)),
                                                QLineEdit::Normal,
                                                (defaultName.isEmpty() ? QStringLiteral("archivo") : defaultName)
                                                    + operations::archiveExtension(format),
                                                &ok).trimmed();
    if (!ok || name.isEmpty())
        return;
    if (const QString reason = filesystem::invalidNameReason(name); !reason.isEmpty()) {
        QMessageBox::warning(this, title, tr("\"%1\" no es un nombre válido.\n\n%2").arg(name, reason));
        return;
    }
    const QString outPath = QDir(p.model->currentPath()).filePath(name);
    if (QFile::exists(outPath) && QMessageBox::question(this, title, tr("%1 ya existe. ¿Sobrescribir?").arg(name)) != QMessageBox::Yes)
        return;

    QStringList names;
    for (const QString& path : paths)
        names << QFileInfo(path).fileName();

    auto* process = new QProcess(this);
    auto* progress = new QProgressDialog(tr("Comprimiendo..."), tr("Cancelar"), 0, 0, this);
    progress->setWindowModality(Qt::WindowModal);
    progress->setMinimumDuration(0);
    connect(progress, &QProgressDialog::canceled, process, &QProcess::kill);
    const auto side = m_activeSide;
    connect(process, &QProcess::finished, this, [this, process, progress, outPath, title, side](int exitCode, QProcess::ExitStatus status) {
        progress->close();
        progress->deleteLater();
        process->deleteLater();
        const QString errorText = QString::fromLocal8Bit(process->readAllStandardError()).trimmed().left(300);
        if (status != QProcess::NormalExit || exitCode != 0) {
            QFile::remove(outPath); // never leave a half-written archive behind
            if (!progress->wasCanceled())
                QMessageBox::warning(this, title, tr("No se pudo crear el archivo: %1").arg(errorText));
        } else {
            statusBar()->showMessage(tr("Archivo creado: %1").arg(QDir::toNativeSeparators(outPath)), 4000);
        }
        navigateTo(side, panel(side).model->currentPath());
    });
    connect(process, &QProcess::errorOccurred, this, [this, process, progress, title](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        progress->close();
        progress->deleteLater();
        process->deleteLater();
        QMessageBox::warning(this, title, tr("No se pudo crear el archivo: %1").arg(process->errorString()));
    });
    process->setWorkingDirectory(p.model->currentPath());
    process->start(tar, operations::tarCreateArgs(format, outPath, p.model->currentPath(), names));
}

void MainWindow::extractSelectedZip() {
    Panel& p = panel(m_activeSide);
    const int row = p.view->currentIndex().row();
    if (row < 0 || p.model->entryAt(row).isDir
        || QFileInfo(p.model->entryAt(row).name).suffix().compare(QStringLiteral("zip"), Qt::CaseInsensitive) != 0) {
        QMessageBox::warning(this, tr("Extraer aquí"), tr("Selecciona un archivo .zip."));
        return;
    }

    const QString zipPath = QDir(p.model->currentPath()).filePath(p.model->entryAt(row).name);
    const QString destDir = QDir(p.model->currentPath()).filePath(QFileInfo(zipPath).completeBaseName());

    QProgressDialog progress(tr("Extrayendo..."), tr("Cancelar"), 0, 100, this);
    progress.setWindowModality(Qt::WindowModal);
    progress.setMinimumDuration(0);
    progress.setAutoClose(true);

    QString error;
    const bool success = extractZip(zipPath, destDir, &error, [&progress](int current, int total) {
        progress.setMaximum(total);
        progress.setValue(current);
        return !progress.wasCanceled();
    });

    if (!success && !error.isEmpty())
        QMessageBox::warning(this, tr("Extraer aquí"), error);
    navigateTo(m_activeSide, p.model->currentPath());
}

void MainWindow::openSearch() {
    SearchDialog dialog(panel(m_activeSide).model->currentPath(), m_fileIndex, this);
    if (dialog.exec() != QDialog::Accepted)
        return;

    const PanelSide targetSide = m_activeSide;
    const QString fileName = dialog.chosenFileName();
    navigateTo(m_activeSide, dialog.chosenDirectory(), [this, targetSide, fileName](bool ok) {
        if (!ok || fileName.isEmpty())
            return;
        Panel& p = panel(targetSide);
        for (int row = 0; row < p.model->rowCount(); ++row) {
            if (p.model->entryAt(row).name == fileName) {
                p.view->setCurrentIndex(p.model->index(row, 0));
                break;
            }
        }
    });
}

void MainWindow::openBookmarks() {
    BookmarksDialog dialog(m_settings, panel(m_activeSide).model->currentPath(), this);
    const bool accepted = dialog.exec() == QDialog::Accepted;
    rebuildBookmarksBar(); // the dialog may have added or removed some even if cancelled
    if (accepted)
        navigateTo(m_activeSide, dialog.chosenPath());
}

void MainWindow::openMultiRename() {
    Panel& p = panel(m_activeSide);
    QStringList names;
    for (int row = 0; row < p.model->rowCount(); ++row) {
        if (p.model->isMarked(row))
            names << p.model->entryAt(row).name;
    }
    if (names.isEmpty()) {
        QMessageBox::information(this, tr("Renombrado múltiple"),
                                  tr("Marca los archivos a renombrar con Insert primero."));
        return;
    }

    if (!archivePathFor(p.model->currentPath()).isEmpty()) {
        QMessageBox::warning(this, tr("Renombrado múltiple"),
                              tr("Estás dentro de un archivo comprimido abierto (copia de solo lectura): los cambios no se guardarían en el archivo."));
        return;
    }
    MultiRenameDialog dialog(p.model->currentPath(), names, this);
    dialog.exec();

    if (!dialog.renamedPairs().isEmpty()) {
        operations::UndoAction undo;
        undo.kind = operations::UndoActionKind::Rename;
        undo.pairs = dialog.renamedPairs();
        undo.description = tr("Renombrar %1 elemento(s)").arg(dialog.renamedPairs().size());
        m_undoManager.push(std::move(undo));
        updateUndoAction();
    }

    navigateTo(m_activeSide, p.model->currentPath()); // refresh to show any new names
}

void MainWindow::openFileProperties() {
    Panel& p = panel(m_activeSide);
    const int row = p.view->currentIndex().row();
    if (row < 0) {
        QMessageBox::warning(this, tr("Propiedades"), tr("Selecciona un archivo o carpeta."));
        return;
    }
    PropertiesDialog dialog(QDir(p.model->currentPath()).filePath(p.model->entryAt(row).name), this);
    dialog.exec();

    if (!dialog.renamedFrom().isEmpty()) {
        operations::UndoAction undo;
        undo.kind = operations::UndoActionKind::Rename;
        undo.pairs = { { dialog.renamedFrom(), dialog.renamedTo() } };
        undo.description = tr("Renombrar \"%1\"").arg(QFileInfo(dialog.renamedFrom()).fileName());
        m_undoManager.push(std::move(undo));
        updateUndoAction();
    }

    navigateTo(m_activeSide, p.model->currentPath()); // refresh in case the name/attributes changed
}

void MainWindow::openHelp(int tabIndex) {
    HelpDialog dialog(this);
    dialog.showTab(tabIndex == 1 ? HelpDialog::AcercaDeTab : HelpDialog::AyudaTab);
    dialog.exec();
}

// Ctrl+F: a small filter box above the active panel. Rows that do not match are hidden (and cannot be
// marked); ".." stays. It clears itself when the panel goes to another folder.
void MainWindow::openQuickFilter() {
    Panel& p = panel(m_activeSide);
    if (!p.filterEdit)
        return;
    p.filterEdit->show();
    p.filterEdit->setFocus();
    p.filterEdit->selectAll();
}

void MainWindow::applyNameFilter(Panel& p) {
    p.model->setNameFilter(p.filterEdit ? p.filterEdit->text() : QString());
    for (QAbstractItemView* view : {static_cast<QAbstractItemView*>(p.table), static_cast<QAbstractItemView*>(p.brief)}) {
        for (int row = 0; row < p.model->rowCount(); ++row) {
            const bool hide = p.model->isFilteredOut(row);
            if (auto* table = qobject_cast<QTableView*>(view))
                table->setRowHidden(row, hide);
            else if (auto* list = qobject_cast<QListView*>(view))
                list->setRowHidden(row, hide);
        }
    }
    const int visible = [&p]() {
        int n = 0;
        for (int row = 0; row < p.model->rowCount(); ++row)
            n += p.model->isFilteredOut(row) ? 0 : 1;
        return n;
    }();
    if (!p.model->nameFilter().isEmpty())
        statusBar()->showMessage(tr("Filtro: %1 de %2 elementos").arg(visible).arg(p.model->rowCount()), 3000);
}

void MainWindow::openEmptyFolders() {
    const PanelSide side = m_activeSide;
    EmptyFoldersDialog dialog(panel(side).model->currentPath(), this);
    dialog.exec();
    navigateTo(side, panel(side).model->currentPath());
}

// The toolbar's buttons in creation order. Each button gets one of these keys (so the choice of hidden
// buttons survives new buttons being added and language changes). If the count ever stops matching the
// buttons actually created, customizing is simply switched off rather than hiding the wrong ones.
static const QStringList& toolbarKeys() {
    static const QStringList keys = {
        QStringLiteral("back"),    QStringLiteral("forward"), QStringLiteral("up"),        QStringLiteral("refresh"),
        QStringLiteral("view"),    QStringLiteral("edit"),    QStringLiteral("copy"),      QStringLiteral("move"),
        QStringLiteral("undo"),    QStringLiteral("newfolder"), QStringLiteral("delete"),  QStringLiteral("search"),
        QStringLiteral("bookmarks"), QStringLiteral("diskspace"), QStringLiteral("terminal"), QStringLiteral("quickview"),
        QStringLiteral("sync"),    QStringLiteral("zip"),     QStringLiteral("ftp"),       QStringLiteral("transfers"),
        QStringLiteral("palette"), QStringLiteral("settings")};
    return keys;
}

void MainWindow::tagToolbarActions() {
    int next = 0;
    for (QAction* action : m_toolBar->actions()) {
        if (action->isSeparator())
            continue;
        action->setData(next < toolbarKeys().size() ? toolbarKeys().at(next) : QString());
        ++next;
    }
    if (next != toolbarKeys().size()) {
        for (QAction* action : m_toolBar->actions())
            action->setData(QString()); // out of step: do not risk hiding the wrong button
        return;
    }
    // Short labels (same order as toolbarKeys()); shown under the icons when "text and icons" is on.
    const QStringList labels = {
        tr("Atrás"), tr("Adelante"), tr("Subir"), tr("Refrescar"), tr("Ver"), tr("Editar"), tr("Copiar"),
        tr("Mover"), tr("Deshacer"), tr("Carpeta"), tr("Borrar"), tr("Buscar"), tr("Marcadores"), tr("Disco"),
        tr("Terminal"), tr("Vista rápida"), tr("Sincronizar"), tr("ZIP"), tr("Servidor"), tr("Transfer."),
        tr("Comandos"), tr("Ajustes")};
    for (QAction* action : m_toolBar->actions()) {
        const int idx = toolbarKeys().indexOf(action->data().toString());
        if (idx >= 0 && idx < labels.size())
            action->setText(labels.at(idx));
    }
    applyToolbarLabels();
}

void MainWindow::applyToolbarLabels() {
    const bool labels = m_settings.toolbarLabels();
    m_toolBar->setToolButtonStyle(labels ? Qt::ToolButtonTextUnderIcon : Qt::ToolButtonIconOnly);
    m_toolBar->setIconSize(labels ? QSize(28, 28) : QSize(22, 22));
}

void MainWindow::applyToolbarVisibility() {
    const QStringList hidden = m_settings.hiddenToolbarButtons();
    for (QAction* action : m_toolBar->actions()) {
        if (!action->isSeparator())
            action->setVisible(!hidden.contains(action->data().toString()) || action->data().toString().isEmpty());
    }
    // A separator is shown only between two visible buttons (never first, last or doubled).
    bool previousVisibleIsButton = false;
    QAction* pendingSeparator = nullptr;
    for (QAction* action : m_toolBar->actions()) {
        if (action->isSeparator()) {
            action->setVisible(false);
            if (previousVisibleIsButton)
                pendingSeparator = action;
            continue;
        }
        if (!action->isVisible())
            continue;
        if (pendingSeparator) {
            pendingSeparator->setVisible(true);
            pendingSeparator = nullptr;
        }
        previousVisibleIsButton = true;
    }
}

void MainWindow::customizeToolbar() {
    const QStringList hidden = m_settings.hiddenToolbarButtons();
    QVector<ToolbarButtonsDialog::Entry> entries;
    for (QAction* action : m_toolBar->actions()) {
        const QString key = action->data().toString();
        if (action->isSeparator() || key.isEmpty())
            continue;
        entries.append({key, action->toolTip(), action->icon(), !hidden.contains(key)});
    }
    if (entries.isEmpty())
        return;
    ToolbarButtonsDialog dialog(entries, this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    m_settings.setHiddenToolbarButtons(dialog.hiddenKeys());
    applyToolbarVisibility();
}

void MainWindow::openDuplicates() {
    const PanelSide side = m_activeSide;
    DuplicatesDialog dialog(panel(side).model->currentPath(), this);
    connect(&dialog, &DuplicatesDialog::goToFolder, this, [this, side](const QString& folder) { navigateTo(side, folder); });
    dialog.exec();
    navigateTo(side, panel(side).model->currentPath()); // files may have gone to the Recycle Bin
}

// Help > "Buscar actualizaciones...": one HTTPS request to GitHub's "latest release" endpoint through the
// system curl. Manual only; it never downloads or runs anything -- at most it opens the release page.
void MainWindow::checkForUpdates() {
    const QString curl = operations::systemCurlPath();
    if (curl.isEmpty()) {
        QMessageBox::warning(this, tr("Actualizaciones"), tr("No se encontró curl en el sistema."));
        return;
    }
    statusBar()->showMessage(tr("Buscando actualizaciones…"));
    auto* process = new QProcess(this);
    const auto fail = [this](const QString& why) {
        statusBar()->clearMessage();
        QMessageBox::warning(this, tr("Actualizaciones"), tr("No se pudo comprobar: %1").arg(why));
    };
    connect(process, &QProcess::errorOccurred, this, [process, fail](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        process->deleteLater();
        fail(process->errorString());
    });
    connect(process, &QProcess::finished, this, [this, process, fail](int exitCode, QProcess::ExitStatus status) {
        process->deleteLater();
        if (status != QProcess::NormalExit || exitCode != 0) {
            fail(filesystem::explainCurlExit(exitCode));
            return;
        }
        statusBar()->clearMessage();
        const auto release = operations::parseLatestRelease(process->readAllStandardOutput());
        if (!release) {
            QMessageBox::information(this, tr("Actualizaciones"),
                                     tr("Todavía no hay versiones publicadas en GitHub, o no se pudo consultar el repositorio."));
            return;
        }
        const QString current = operations::currentVersion();
        if (!operations::isNewerVersion(release->version, current)) {
            QMessageBox::information(this, tr("Actualizaciones"), tr("Tienes la última versión (%1).").arg(current));
            return;
        }
        const auto answer = QMessageBox::question(
            this, tr("Actualizaciones"),
            tr("Hay una versión nueva: %1 (tienes la %2).\n\n¿Abrir la página de descargas?").arg(release->version, current));
        if (answer == QMessageBox::Yes)
            QDesktopServices::openUrl(release->pageUrl);
    });
    process->start(curl, operations::latestReleaseCurlArgs());
}

void MainWindow::updateQuickView() {
    PanelTabs& inactive = panelTabs(core::otherPanel(m_activeSide));
    panelTabs(m_activeSide).container->setVisible(true);
    inactive.container->setVisible(!m_quickViewOn);
    m_quickView->setVisible(m_quickViewOn);
    if (!m_quickViewOn)
        return;
    Panel& p = panel(m_activeSide);
    const int row = p.view->currentIndex().row();
    if (row < 0 || row >= p.model->rowCount() || p.model->entryAt(row).isParentDir)
        m_quickView->showPath(QString());
    else
        m_quickView->showPath(QDir(p.model->currentPath()).filePath(p.model->entryAt(row).name));
}

void MainWindow::updateStatusBar() {
    updateQuickView();
    Panel& p = panel(m_activeSide);
    const int total = p.model->rowCount();
    const int marked = p.model->markedCount();

    int fileCount = 0;
    int dirCount = 0;
    qint64 totalFileBytes = 0;
    for (int row = 0; row < total; ++row) {
        const auto& entry = p.model->entryAt(row);
        if (entry.isParentDir)
            continue; // ".." isn't a real entry of this directory -- don't count it
        if (entry.isDir)
            ++dirCount;
        else {
            ++fileCount;
            totalFileBytes += entry.sizeBytes;
        }
    }
    const QString breakdown = tr("%1 archivo(s), %2 carpeta(s)").arg(fileCount).arg(dirCount);

    if (marked > 0) {
        statusBar()->showMessage(tr("%1 de %2 marcados (Espacio/Insert) — %3 — %4")
                                      .arg(marked)
                                      .arg(total)
                                      .arg(QLocale().formattedDataSize(p.model->markedSizeBytes()))
                                      .arg(breakdown));
    } else {
        statusBar()->showMessage(tr("%1 — %2 — %3")
                                      .arg(breakdown)
                                      .arg(QLocale().formattedDataSize(totalFileBytes))
                                      .arg(p.model->currentPath()));
    }

    // Free space comes from the shared background VolumeMonitor snapshot: nothing here touches the disk.
    const auto* volume = VolumeMonitor::instance().volumeFor(p.model->currentPath());
    m_freeSpaceLabel->setText(volume && volume->bytesTotal > 0
                                  ? tr("Libre: %1 de %2")
                                        .arg(QLocale().formattedDataSize(volume->bytesAvailable),
                                             QLocale().formattedDataSize(volume->bytesTotal))
                                  : QString());
}

namespace {

// Wraps `s` in single quotes for a POSIX shell, escaping any single quote it contains --
// used for the macOS/Linux terminal launch below, where the working directory has to be
// embedded in a shell command line rather than passed as a real argv entry.
QString shellQuoteSingle(QString s) {
    s.replace(QLatin1Char('\''), QStringLiteral("'\\''"));
    return QLatin1Char('\'') + s + QLatin1Char('\'');
}

#if !defined(Q_OS_WIN) && !defined(Q_OS_MACOS)
// Shared by runShellCommand() and openCommandPromptHere(): there's no single standard
// terminal on Linux, so try the common ones in turn. Returns false (caller shows the
// "no terminal found" message) only if none of them are installed.
struct TerminalSpec {
    QString exe;
    QStringList prefixArgs;
};

bool launchLinuxTerminal(const QString& shellLine, const QString& workingDir) {
    const QVector<TerminalSpec> candidates = {
        { QStringLiteral("x-terminal-emulator"), { QStringLiteral("-e") } },
        { QStringLiteral("gnome-terminal"), { QStringLiteral("--") } },
        { QStringLiteral("konsole"), { QStringLiteral("-e") } },
        { QStringLiteral("xfce4-terminal"), { QStringLiteral("-e") } },
        { QStringLiteral("xterm"), { QStringLiteral("-e") } },
    };
    for (const auto& spec : candidates) {
        const QString path = QStandardPaths::findExecutable(spec.exe);
        if (path.isEmpty())
            continue;
        QStringList args = spec.prefixArgs;
        args << QStringLiteral("bash") << QStringLiteral("-c") << shellLine;
        if (QProcess::startDetached(path, args, workingDir))
            return true;
    }
    return false;
}
#endif

} // namespace

bool MainWindow::tryNavigateFromInput(PanelSide side, const QString& input) {
    QString candidate = input.trimmed();
    if (candidate.isEmpty() || candidate.compare(QStringLiteral("cd"), Qt::CaseInsensitive) == 0)
        return false; // empty, or a bare "cd" with nothing to go to -- nothing to navigate

    bool explicitCd = false;
    if (candidate.startsWith(QStringLiteral("cd "), Qt::CaseInsensitive)) {
        candidate = candidate.mid(3).trimmed();
        explicitCd = true;
        if (candidate.isEmpty())
            return false;
    }
    if (candidate.size() >= 2 && candidate.startsWith(QLatin1Char('"')) && candidate.endsWith(QLatin1Char('"')))
        candidate = candidate.mid(1, candidate.size() - 2);

    const bool isUnc = candidate.startsWith(QStringLiteral("\\\\")) || candidate.startsWith(QStringLiteral("//"));
    const bool isDriveAbsolute = candidate.size() >= 2 && candidate[1] == QLatin1Char(':');
    if (!explicitCd && !isUnc && !isDriveAbsolute)
        return false; // an ordinary command like "dir" or "git status", not a path

    const QString absolute = (isUnc || isDriveAbsolute)
        ? candidate
        : QDir(panel(side).model->currentPath()).absoluteFilePath(candidate);

    const QFileInfo info(absolute);
    if (!info.exists() || !info.isDir()) {
        if (explicitCd || isUnc) {
            QMessageBox::warning(this, tr("Cambiar de carpeta"),
                                  tr("No se pudo acceder a \"%1\". Si es una ruta de red, indica también el "
                                     "recurso compartido, por ejemplo \\\\servidor\\recurso.")
                                      .arg(candidate));
            return true; // handled (as a failed navigation attempt) -- don't also run it as a shell command
        }
        return false;
    }

    navigateTo(side, info.absoluteFilePath());
    return true;
}

void MainWindow::handleCommandLineInput(const QString& input) {
    if (tryNavigateFromInput(m_activeSide, input))
        return;
    runShellCommand(input);
}

void MainWindow::runShellCommand(const QString& command) {
    if (command.trimmed().isEmpty())
        return;
    const QString workingDir = panel(m_activeSide).model->currentPath();

#if defined(Q_OS_WIN)
    // ShellExecuteW rather than QProcess::startDetached() -- see openCommandPromptHere()
    // for why: RayoCommander.exe has no console of its own (it's a GUI-subsystem app), so
    // a child cmd.exe spawned via QProcess inherits its invalid standard handles and dies
    // within about a second of trying to use them, before ever showing a window. This was
    // the exact cause of the bottom command line silently doing nothing.
    // /k keeps the console open afterwards so the command's output is actually visible,
    // matching the "run a command, see the result" expectation from the original
    // command-line strip -- just delegated to a real terminal instead of an in-app one.
    const std::wstring dirW = QDir::toNativeSeparators(workingDir).toStdWString();
    const std::wstring paramsW = QStringLiteral("/k %1").arg(command).toStdWString();
    const HINSTANCE result = ShellExecuteW(reinterpret_cast<HWND>(winId()), L"open", filesystem::windowsCmdExe().c_str(), paramsW.c_str(),
                                            dirW.c_str(), SW_SHOWNORMAL);
    if (reinterpret_cast<INT_PTR>(result) <= 32)
        QMessageBox::warning(this, tr("Ejecutar comando"), tr("No se pudo ejecutar el comando."));
#elif defined(Q_OS_MACOS)
    const QString shellLine =
        QStringLiteral("cd %1 && %2").arg(shellQuoteSingle(workingDir), command);
    QString appleScriptLiteral = shellLine;
    appleScriptLiteral.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
    appleScriptLiteral.replace(QLatin1Char('"'), QStringLiteral("\\\""));
    const QString script =
        QStringLiteral("tell application \"Terminal\" to do script \"%1\"").arg(appleScriptLiteral);
    QProcess::startDetached(QStringLiteral("osascript"), { QStringLiteral("-e"), script });
#else
    // "; exec $SHELL" keeps the window open (and interactive) after the command
    // finishes, instead of it flashing shut like a bare `sh -c` would.
    if (!launchLinuxTerminal(command + QStringLiteral("; exec $SHELL"), workingDir)) {
        QMessageBox::warning(this, tr("Ejecutar comando"),
                              tr("No se encontró una terminal instalada (se probó x-terminal-emulator, "
                                 "gnome-terminal, konsole, xfce4-terminal, xterm)."));
    }
#endif
}

void MainWindow::openFileWithDefaultApp(const QString& path, bool elevated) {
#if defined(Q_OS_WIN)
    // ShellExecuteW directly, not QDesktopServices::openUrl(): the latter failed outright
    // for at least one real executable that requests elevation via its own manifest (a
    // reported bug -- an installer .exe, "no hay una aplicación asociada, o falló al
    // iniciarse" even though double-clicking the same file in Explorer works fine).
    // ShellExecuteW is the actual mechanism Explorer itself uses for double-click-open, so
    // matching it here directly is both the fix and the most faithful behavior: with the
    // "open" verb, Windows shows its own UAC consent prompt automatically when (and only
    // when) the target's manifest asks for it -- RayoCommander never decides to elevate
    // anything on its own unless the user explicitly asks via `elevated`.
    const std::wstring pathW = QDir::toNativeSeparators(path).toStdWString();
    const HINSTANCE result = ShellExecuteW(reinterpret_cast<HWND>(winId()), elevated ? L"runas" : L"open",
                                            pathW.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    const auto code = reinterpret_cast<INT_PTR>(result);
    if (code <= 32 && code != ERROR_CANCELLED) {
        const QString reason = filesystem::explainShellExecuteError(static_cast<long>(code));
        QMessageBox::warning(this, tr("Abrir"),
                              tr("No se pudo abrir \"%1\".").arg(QFileInfo(path).fileName()) + QStringLiteral("\n\n")
                                  + (reason.isEmpty() ? tr("No hay una aplicación asociada, o falló al iniciarse.") : reason));
    }
#else
    Q_UNUSED(elevated); // no equivalent concept via QDesktopServices on macOS/Linux
    if (!QDesktopServices::openUrl(QUrl::fromLocalFile(path))) {
        QMessageBox::warning(this, tr("Abrir"),
                              tr("No se pudo abrir \"%1\": no hay una aplicación asociada, o falló al iniciarse.")
                                  .arg(QFileInfo(path).fileName()));
    }
#endif
}

void MainWindow::openCommandPromptHere(bool elevated, QString startPath) {
    if (startPath.isEmpty())
        startPath = panel(m_activeSide).model->currentPath();
    const QString workingDir = startPath;

#if defined(Q_OS_WIN)
    // Making cmd.exe itself `cd /d` to the target as its very first action -- rather than
    // relying on the launcher's "start in this directory" parameter -- is used for BOTH
    // paths here, not just the elevated one. The elevated ("runas") launch is well known
    // to ignore lpDirectory (the original "always sends me to C:\Windows\System32" bug
    // report). A folder name can't contain '"' on Windows (one of the characters NTFS
    // rejects outright), so there's no need to escape it here.
    const QString nativeDir = QDir::toNativeSeparators(workingDir);
    const QString params = QStringLiteral("/k cd /d \"%1\"").arg(nativeDir);
    // Both branches go through ShellExecuteW rather than QProcess::startDetached(), which
    // was the actual cause of the "no window opens" bug report for the non-elevated case:
    // RayoCommander.exe is a GUI-subsystem app with no console of its own, so its
    // stdin/stdout/stderr handles are invalid, and QProcess::startDetached()'s child
    // inherits them -- cmd.exe then dies within about a second of trying to use them,
    // before ever painting a window. ShellExecuteW always gives the child a fresh, valid
    // console regardless of the caller's own handles (that's also why the elevated
    // "runas" branch never had this problem), so using it for both verbs ("open" here,
    // "runas" below) fixes the non-elevated case and removes the asymmetry between them.
    const std::wstring dirW = nativeDir.toStdWString();
    const std::wstring paramsW = params.toStdWString();
    const wchar_t* verb = elevated ? L"runas" : L"open";
    const HINSTANCE result =
        ShellExecuteW(reinterpret_cast<HWND>(winId()), verb, filesystem::windowsCmdExe().c_str(), paramsW.c_str(), dirW.c_str(), SW_SHOWNORMAL);
    // > 32 means success; anything else is an error code, most commonly ERROR_CANCELLED if
    // the user simply dismissed the UAC prompt on the elevated path -- not worth a scary
    // error dialog for that specific, deliberate case.
    const auto code = reinterpret_cast<INT_PTR>(result);
    if (code <= 32 && code != ERROR_CANCELLED) {
        QMessageBox::warning(this, tr("Símbolo del sistema"),
                              elevated ? tr("No se pudo abrir el símbolo del sistema como administrador.")
                                       : tr("No se pudo abrir el símbolo del sistema."));
    }
#elif defined(Q_OS_MACOS)
    QString shellLine = QStringLiteral("cd %1").arg(shellQuoteSingle(workingDir));
    if (elevated)
        shellLine += QStringLiteral(" && sudo -s"); // prompts for the password inside the terminal itself
    QString appleScriptLiteral = shellLine;
    appleScriptLiteral.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
    appleScriptLiteral.replace(QLatin1Char('"'), QStringLiteral("\\\""));
    const QString script =
        QStringLiteral("tell application \"Terminal\" to do script \"%1\"").arg(appleScriptLiteral);
    QProcess::startDetached(QStringLiteral("osascript"), { QStringLiteral("-e"), script });
#else
    const QString shellLine = elevated ? QStringLiteral("sudo -s") : QStringLiteral("exec $SHELL");
    if (!launchLinuxTerminal(shellLine, workingDir)) {
        QMessageBox::warning(this, tr("Símbolo del sistema"),
                              tr("No se encontró una terminal instalada (se probó x-terminal-emulator, "
                                 "gnome-terminal, konsole, xfce4-terminal, xterm)."));
    }
#endif
}

QVector<CommandPaletteEntry> MainWindow::paletteEntries() {
    // Same labels the menus already use (minus their "\tShortcut" suffix, since the
    // palette shows the shortcut separately) -- one source of truth for the wording, two
    // ways to reach the same command. Deliberately only the meaningful, discrete actions
    // (not MoveSelectionUp/ToggleSelection/... -- those aren't "commands" a user would
    // search for by name, they're what the arrow keys already do).
    QVector<CommandPaletteEntry> entries = {
        { CommandId::OpenViewer, tr("Ver"), {} },
        { CommandId::OpenEditor, tr("Editar"), {} },
        { CommandId::CopySelected, tr("Copiar"), {} },
        { CommandId::MoveSelected, tr("Mover"), {} },
        { CommandId::ClipboardCopy, tr("Copiar al portapapeles"), {} },
        { CommandId::ClipboardCut, tr("Cortar al portapapeles"), {} },
        { CommandId::ClipboardPaste, tr("Pegar"), {} },
        { CommandId::QuickView, tr("Vista rápida (Ctrl+Q)"), {} },
        { CommandId::QuickRename, tr("Renombrar"), {} },
        { CommandId::CreateDirectory, tr("Crear directorio"), {} },
        { CommandId::DeleteSelected, tr("Borrar"), {} },
        { CommandId::FileProperties, tr("Propiedades..."), {} },
        { CommandId::MultiRename, tr("Renombrado múltiple..."), {} },
        { CommandId::CompareFiles, tr("Comparar archivos..."), {} },
        { CommandId::ComputeChecksum, tr("Sumas de verificación (MD5/SHA-256)..."), {} },
        { CommandId::SplitFile, tr("Dividir archivo..."), {} },
        { CommandId::JoinFiles, tr("Unir archivos..."), {} },
        { CommandId::CompressToZip, tr("Comprimir a ZIP..."), {} },
        { CommandId::CompressToArchive, tr("Comprimir a 7z / tar.gz..."), {} },
        { CommandId::ExtractHere, tr("Extraer aquí"), {} },
        { CommandId::Undo, tr("Deshacer"), {} },
        { CommandId::Search, tr("Buscar archivos..."), {} },
        { CommandId::JumpToDirectory, tr("Saltar a directorio (NCD)..."), {} },
        { CommandId::OpenNetworkPath, tr("Abrir ruta de red..."), {} },
        { CommandId::Bookmarks, tr("Marcadores..."), {} },
        { CommandId::CompareDirectories, tr("Comparar directorios"), {} },
        { CommandId::SyncDirectories, tr("Sincronizar directorios"), {} },
        { CommandId::RemoteCopy, tr("Copiar desde/hacia servidor FTP/SFTP"), {} },
        { CommandId::SendToDevice, tr("Enviar a otro equipo"), {} },
        { CommandId::CopyPath, tr("Copiar ruta completa (Ctrl+Shift+C)"), {} },
        { CommandId::CopyName, tr("Copiar nombre"), {} },
        { CommandId::ViewFull, tr("Vista completa del panel (Ctrl+F3)"), {} },
        { CommandId::ViewMedium, tr("Vista media del panel: nombre, tamaño, fecha (Ctrl+F2)"), {} },
        { CommandId::ViewBrief, tr("Vista breve del panel: nombres en columnas (Ctrl+F1)"), {} },
        { CommandId::ViewThumbnails, tr("Vista de miniaturas del panel (Ctrl+F4)"), {} },
        { CommandId::UserMenu, tr("Menú de usuario..."), {} },
        { CommandId::DiskUsageAnalyzer, tr("Espacio en disco..."), {} },
        { CommandId::OpenCommandPromptHere, tr("Símbolo del sistema aquí"), {} },
        { CommandId::ToggleTerminal, tr("Terminal integrado"), {} },
        { CommandId::NewTab, tr("Nueva pestaña"), {} },
        { CommandId::CloseTab, tr("Cerrar pestaña"), {} },
        { CommandId::NextTab, tr("Pestaña siguiente"), {} },
        { CommandId::PreviousTab, tr("Pestaña anterior"), {} },
        { CommandId::NavigateBack, tr("Atrás"), {} },
        { CommandId::NavigateForward, tr("Adelante"), {} },
        { CommandId::OpenOptions, tr("Configuración..."), {} },
        { CommandId::EditShortcuts, tr("Atajos de teclado..."), {} },
        { CommandId::OpenHelp, tr("Ayuda"), {} },
        { CommandId::CheckUpdates, tr("Buscar actualizaciones..."), {} },
        { CommandId::FindEmptyFolders, tr("Buscar carpetas vacías..."), {} },
        { CommandId::CustomizeToolbar, tr("Botones de la barra de herramientas..."), {} },
        { CommandId::QuickFilter, tr("Filtrar el panel por nombre"), {} },
        { CommandId::ToggleFullScreen, tr("Pantalla completa (F11)"), {} },
        { CommandId::Redo, tr("Rehacer (Ctrl+Y)"), {} },
        { CommandId::PanelFontLarger, tr("Letra de los paneles más grande (Ctrl++)"), {} },
        { CommandId::PanelFontSmaller, tr("Letra de los paneles más pequeña (Ctrl+-)"), {} },
        { CommandId::PanelFontReset, tr("Letra de los paneles: tamaño original (Ctrl+0)"), {} },
        { CommandId::FindDuplicates, tr("Buscar duplicados..."), {} },
        { CommandId::RefreshPanel, tr("Refrescar panel"), {} },
        { CommandId::RefreshAll, tr("Refrescar ambos paneles (Ctrl+Shift+R)"), {} },
        { CommandId::EnterDirectory, tr("Entrar a la carpeta"), {} },
        { CommandId::ParentDirectory, tr("Subir a la carpeta padre"), {} },
        { CommandId::SwitchPanel, tr("Cambiar de panel"), {} },
        { CommandId::Quit, tr("Salir"), {} },
    };
#if defined(Q_OS_WIN)
    entries.push_back({ CommandId::OpenCommandPromptHereElevated, tr("Símbolo del sistema aquí (administrador)"), {} });
#endif

    // Fill in shortcutHint from whatever's actually bound in KeymapTable, so the palette
    // never shows a shortcut that's drifted out of sync with the real one.
    for (CommandPaletteEntry& entry : entries) {
        for (const input::KeyBinding& binding : input::defaultBindings()) {
            if (binding.command == entry.command) {
                entry.shortcutHint = input::effectiveSequence(binding).toString(QKeySequence::NativeText);
                break;
            }
        }
    }
    return entries;
}

void MainWindow::openShortcuts() {
    ShortcutsDialog dialog(paletteEntries(), input::keyRemaps(), this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    const input::KeyRemap remaps = dialog.remaps();
    m_settings.setKeyRemaps(remaps);
    input::setKeyRemaps(remaps);
    statusBar()->showMessage(tr("Atajos actualizados."), 3000);
}

void MainWindow::openCommandPalette() {
    CommandPaletteDialog dialog(paletteEntries(), this);
    if (dialog.exec() == QDialog::Accepted)
        execute(dialog.chosenCommand(), m_activeSide);
}

void MainWindow::openDiskUsageAnalyzer(QString startPath) {
    if (startPath.isEmpty())
        startPath = panel(m_activeSide).model->currentPath();
    DiskUsageDialog dialog(startPath, this);
    if (dialog.exec() != QDialog::Accepted)
        return;

    const PanelSide targetSide = m_activeSide;
    const QString fileName = dialog.chosenFileName();
    navigateTo(m_activeSide, dialog.chosenDirectory(), [this, targetSide, fileName](bool ok) {
        if (!ok || fileName.isEmpty())
            return;
        Panel& p = panel(targetSide);
        for (int row = 0; row < p.model->rowCount(); ++row) {
            if (p.model->entryAt(row).name == fileName) {
                p.view->setCurrentIndex(p.model->index(row, 0));
                break;
            }
        }
    });
}

void MainWindow::updateUndoAction() {
    if (m_undoAction)
        m_undoAction->setEnabled(m_undoManager.canUndo());
    if (m_redoAction)
        m_redoAction->setEnabled(m_undoManager.canRedo());
}

void MainWindow::undoLastAction() {
    const auto action = m_undoManager.popForUndo();
    if (!action)
        return;
    updateUndoAction();

    QStringList failed;
    switch (action->kind) {
    case operations::UndoActionKind::CreateDirectory: {
        const QString path = action->pairs.first().first;
        if (QDir(path).exists() && !QDir().rmdir(path))
            failed << tr("\"%1\" (ya no está vacía)").arg(QFileInfo(path).fileName());
        break;
    }
    case operations::UndoActionKind::Rename: {
        for (const auto& [oldPath, newPath] : action->pairs) {
            const bool caseOnly = oldPath.compare(newPath, Qt::CaseInsensitive) == 0;
            if ((!caseOnly && QFile::exists(oldPath)) || !QFile::exists(newPath) || !QFile::rename(newPath, oldPath))
                failed << QFileInfo(newPath).fileName();
        }
        break;
    }
    case operations::UndoActionKind::Copy: {
        // A copy never touches the source, so undoing it just removes what F5 created --
        // to the trash, same as F8, not a permanent delete.
        for (const auto& [source, dest] : action->pairs) {
            Q_UNUSED(source);
            if (QFile::exists(dest) && !QFile::moveToTrash(dest))
                failed << QFileInfo(dest).fileName();
        }
        break;
    }
    case operations::UndoActionKind::Delete: {
        for (const auto& [originalPath, pathInTrash] : action->pairs) {
            if (QFileInfo::exists(originalPath)) {
                failed << QFileInfo(originalPath).fileName(); // something with that name is back already
                continue;
            }
            if (!filesystem::restoreFromTrash(originalPath, pathInTrash))
                failed << tr("\"%1\" (no está en la papelera)").arg(QFileInfo(originalPath).fileName());
        }
        break;
    }
    case operations::UndoActionKind::Move: {
        for (const auto& [originalPath, dest] : action->pairs) {
            if (!QFile::exists(dest)) {
                failed << QFileInfo(dest).fileName();
                continue;
            }
            if (QFile::exists(originalPath)) {
                failed << QFileInfo(dest).fileName(); // something's already there now
                continue;
            }
            QDir().mkpath(QFileInfo(originalPath).absolutePath());
            // A same-drive rename is the common case; cross-drive (or cross-device on
            // Linux/macOS) can't be renamed in place, so fall back to copy + remove.
            const bool ok = QFile::rename(dest, originalPath)
                || (QFile::copy(dest, originalPath) && QFile::remove(dest));
            if (!ok)
                failed << QFileInfo(dest).fileName();
        }
        break;
    }
    }

    // Only a fully reverted rename/move can be redone; anything else drops what was redoable.
    if (failed.isEmpty() && operations::UndoManager::isRedoable(action->kind))
        m_undoManager.pushRedo(*action);
    else
        m_undoManager.clearRedo();
    updateUndoAction();

    if (!failed.isEmpty()) {
        QMessageBox::warning(this, tr("Deshacer"),
                              tr("No se pudo deshacer del todo \"%1\":\n%2")
                                  .arg(action->description, failed.join(QStringLiteral(", "))));
    }

    // Undo can touch either panel regardless of which is active (e.g. undoing a move
    // affects both the source and destination side), so refresh both.
    navigateTo(PanelSide::Left, panel(PanelSide::Left).model->currentPath());
    navigateTo(PanelSide::Right, panel(PanelSide::Right).model->currentPath());
}

void MainWindow::redoLastAction() {
    const auto action = m_undoManager.popForRedo();
    if (!action)
        return;

    QStringList failed;
    QVector<QPair<QString, QString>> applied;
    for (const auto& [from, to] : action->pairs) {
        const bool caseOnly = from.compare(to, Qt::CaseInsensitive) == 0;
        if (!QFile::exists(from) || (!caseOnly && QFile::exists(to))) {
            failed << QFileInfo(from).fileName();
            continue;
        }
        if (action->kind == operations::UndoActionKind::Move)
            QDir().mkpath(QFileInfo(to).absolutePath());
        // A same-drive rename is the usual case; a move across drives falls back to copy + remove.
        const bool ok = QFile::rename(from, to)
            || (action->kind == operations::UndoActionKind::Move && QFile::copy(from, to) && QFile::remove(from));
        if (ok)
            applied.push_back({ from, to });
        else
            failed << QFileInfo(from).fileName();
    }
    // Whatever was re-applied can be undone again, even when part of the batch failed.
    if (!applied.isEmpty()) {
        operations::UndoAction redone = *action;
        redone.pairs = applied;
        m_undoManager.restoreForUndo(std::move(redone));
    }
    updateUndoAction();

    if (!failed.isEmpty()) {
        QMessageBox::warning(this, tr("Rehacer"),
                              tr("No se pudo rehacer del todo \"%1\":\n%2")
                                  .arg(action->description, failed.join(QStringLiteral(", "))));
    } else {
        statusBar()->showMessage(tr("Rehecho: %1").arg(action->description), 4000);
    }
    navigateTo(PanelSide::Left, panel(PanelSide::Left).model->currentPath());
    navigateTo(PanelSide::Right, panel(PanelSide::Right).model->currentPath());
}

void MainWindow::showPanelContextMenu(PanelSide side, const QPoint& globalPos) {
    m_activeSide = side;
    Panel& p = panel(side);
    const int row = p.view->currentIndex().row();
    const bool hasSelection = row >= 0;
    const bool isFile = hasSelection && !p.model->entryAt(row).isDir;
    const bool isZip = isFile
        && QFileInfo(p.model->entryAt(row).name).suffix().compare(QStringLiteral("zip"), Qt::CaseInsensitive) == 0;
    const bool isDirEntry = hasSelection && p.model->entryAt(row).isDir;
    // The ".." row is a real, isDir=true entry (so "Espacio en disco aquí"/"Símbolo del
    // sistema aquí" below correctly target the parent folder), but it isn't a real file
    // to copy/move/delete/compress/rename -- canOperateOnSelection gates just those.
    const bool canOperateOnSelection = hasSelection && !p.model->entryAt(row).isParentDir;

    QMenu menu(this);
    auto addCmd = [&](const QString& text, CommandId cmd, bool enabled = true) {
        QAction* action = menu.addAction(text, this, [this, cmd, side]() { execute(cmd, side); });
        action->setEnabled(enabled);
        return action;
    };

#if defined(Q_OS_WIN)
    // Matches Explorer's own context menu: "Abrir" first (bold/default there; a plain
    // first entry here), and "Ejecutar como administrador" only for something Windows
    // would actually let you elevate -- not, say, a .txt file.
    if (isFile) {
        const QString path = QDir(panel(side).model->currentPath()).filePath(p.model->entryAt(row).name);
        const QString suffix = QFileInfo(path).suffix().toLower();
        const bool isExecutable = suffix == QLatin1String("exe") || suffix == QLatin1String("bat")
            || suffix == QLatin1String("cmd") || suffix == QLatin1String("com") || suffix == QLatin1String("msi");
        auto* openAction = menu.addAction(tr("Abrir"), this, [this, side, path]() {
            m_activeSide = side;
            openFileWithDefaultApp(path, /*elevated=*/false);
        });
        QFont boldFont = openAction->font();
        boldFont.setBold(true);
        openAction->setFont(boldFont); // the default action, same visual cue Explorer gives it
        if (isExecutable) {
            menu.addAction(tr("Ejecutar como administrador"), this, [this, side, path]() {
                m_activeSide = side;
                openFileWithDefaultApp(path, /*elevated=*/true);
            });
        }
        menu.addSeparator();
    }
#endif

    addCmd(tr("Ver"), CommandId::OpenViewer, isFile);
    addCmd(tr("Editar"), CommandId::OpenEditor, isFile);
    menu.addSeparator();
    addCmd(tr("Copiar"), CommandId::CopySelected, canOperateOnSelection);
    addCmd(tr("Mover"), CommandId::MoveSelected, canOperateOnSelection);
    addCmd(tr("Borrar"), CommandId::DeleteSelected, canOperateOnSelection);
    addCmd(tr("Renombrar"), CommandId::QuickRename, canOperateOnSelection);
    menu.addSeparator();
    addCmd(tr("Copiar al portapapeles"), CommandId::ClipboardCopy, canOperateOnSelection);
    addCmd(tr("Cortar al portapapeles"), CommandId::ClipboardCut, canOperateOnSelection);
    addCmd(tr("Pegar"), CommandId::ClipboardPaste); // pastes into the current folder regardless of selection
    addCmd(tr("Copiar ruta completa\tCtrl+Shift+C"), CommandId::CopyPath, canOperateOnSelection);
    addCmd(tr("Copiar nombre"), CommandId::CopyName, canOperateOnSelection);
    menu.addSeparator();
    addCmd(tr("Comprimir a ZIP..."), CommandId::CompressToZip, canOperateOnSelection);
    addCmd(tr("Comprimir a 7z / tar.gz..."), CommandId::CompressToArchive, canOperateOnSelection);
    addCmd(tr("Extraer aquí"), CommandId::ExtractHere, isZip);
    menu.addSeparator();
    addCmd(tr("Crear directorio..."), CommandId::CreateDirectory);
    addCmd(tr("Renombrado múltiple..."), CommandId::MultiRename);
    menu.addSeparator();
    menu.addAction(tr("Espacio en disco aquí..."), this, [this, side, row, isDirEntry]() {
        m_activeSide = side;
        QString target;
        if (isDirEntry)
            target = QDir(panel(side).model->currentPath()).filePath(panel(side).model->entryAt(row).name);
        openDiskUsageAnalyzer(target);
    });
    menu.addSeparator();
    auto cmdPromptTarget = [this, side, row, isDirEntry]() {
        m_activeSide = side;
        return isDirEntry ? QDir(panel(side).model->currentPath()).filePath(panel(side).model->entryAt(row).name)
                           : panel(side).model->currentPath();
    };
    menu.addAction(tr("Símbolo del sistema aquí"), this,
                    [this, cmdPromptTarget]() { openCommandPromptHere(false, cmdPromptTarget()); });
#if defined(Q_OS_WIN)
    menu.addAction(tr("Símbolo del sistema aquí (administrador)"), this,
                    [this, cmdPromptTarget]() { openCommandPromptHere(true, cmdPromptTarget()); });
#endif
    menu.addSeparator();
    addCmd(tr("Propiedades..."), CommandId::FileProperties, hasSelection);

    menu.exec(globalPos);
}

} // namespace rc::ui
