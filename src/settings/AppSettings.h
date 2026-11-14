// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/PanelSide.h"

#include <QMap>
#include <QPair>
#include <QSettings>
#include <QByteArray>
#include <QString>
#include <QStringList>
#include <QVector>

namespace rc::settings {

/// A user menu (F2) entry: a label shown in the picker, and the command line executed
/// in the active panel's current directory.
struct UserMenuEntry {
    QString label;
    QString command;
};

/// A user-loaded .qm translation file (Options -> "Cargar paquete de idioma..."),
/// remembered across restarts so it doesn't have to be re-browsed-to every time.
struct LanguagePack {
    QString label;
    QString qmPath;
};

/// Thin QSettings wrapper -- the one place that knows the persisted keys, so nothing
/// else in the app hardcodes a QSettings key string.
class AppSettings {
public:
    AppSettings() = default;

    /// Backs onto an explicit .ini file instead of the platform's default location
    /// (the registry, on Windows) -- used by tests so they never touch a real user's
    /// settings, and available for a future "portable mode" too.
    explicit AppSettings(const QString& iniPath) : m_settings(iniPath, QSettings::IniFormat) {}

    /// 0 = automatic (matches CopyOptions' own default heuristic).
    int copyThreadCount() const;
    void setCopyThreadCount(int count);

    /// Stored as the underlying int of operations::OverwritePolicy; settings doesn't
    /// depend on the operations module just for this one enum, so it's read/written as
    /// a plain int and the caller (MainWindow) casts it.
    /// 0..3 are operations::OverwritePolicy values (Skip, Overwrite, Rename, OverwriteIfNewer);
    /// kCopyPolicyAsk (the default) means "show the conflict-comparison dialog when something
    /// already exists in the destination".
    static constexpr int kCopyPolicyAsk = 4;
    int copyOverwritePolicy() const;
    void setCopyOverwritePolicy(int policy);

    /// One of "classic", "dark", "light" -- see ui::ThemeManager for how these map to
    /// actual Theme instances. Defaults to "classic".
    QString themeId() const;
    void setThemeId(const QString& id);

    /// Whether hidden files/folders (Windows hidden attribute, or a Unix dotfile) show
    /// up in the panels at all. Defaults to false, matching Explorer's own default.
    bool showHiddenFiles() const;
    void setShowHiddenFiles(bool show);

    /// "Modo compacto": shrinks panel row font/height to fit more entries on screen.
    /// Defaults to false (normal size).
    bool compactPanels() const;
    void setCompactPanels(bool compact);

    /// Per-side panel column layout: 0 = Completa (all columns), 1 = Media (name, size,
    /// date), 2 = Breve (names only). Out-of-range stored values fall back to 0.
    /// "Restaurar sesión": the tabs (folder paths) open on each side and which one was active when
    /// the app closed, plus the window geometry. On by default.
    /// Key remaps: default sequence text -> new sequence text ("" = unbound). See input::KeyRemap.
    QMap<QString, QString> keyRemaps() const;
    void setKeyRemaps(const QMap<QString, QString>& remaps);

    /// Toolbar buttons the user chose to hide (stable keys, see MainWindow::toolbarKeys()).
    /// Toolbar buttons show a short text under the icon (default) or only the icon.
    /// Column widths of a panel side (text made by PanelTableView::widthsState()).
    QString columnState(core::PanelSide side) const;
    void setColumnState(core::PanelSide side, const QString& state);
    /// Points added to (or taken from) the panels' letters, -3..+8 (0 = the theme's size).
    int panelFontDelta() const;
    void setPanelFontDelta(int delta);
    bool toolbarLabels() const;
    void setToolbarLabels(bool on);
    QStringList hiddenToolbarButtons() const;
    void setHiddenToolbarButtons(const QStringList& keys);

    bool restoreSession() const;
    void setRestoreSession(bool restore);
    QStringList sessionTabs(core::PanelSide side) const;
    int sessionActiveTab(core::PanelSide side) const;
    void saveSessionSide(core::PanelSide side, const QStringList& tabs, int activeTab);
    QByteArray windowGeometry() const;
    void setWindowGeometry(const QByteArray& geometry);

    int viewMode(core::PanelSide side) const;
    void setViewMode(core::PanelSide side, int mode);

    /// "es" (Spanish, the tr() source text -- no translator needed) or "en" (the
    /// bundled compiled catalog) by default; can also be the absolute path of a
    /// user-loaded .qm file from languagePacks(), used as-is by TranslationManager.
    QString languageId() const;
    void setLanguageId(const QString& id);

    QVector<LanguagePack> languagePacks() const;
    void addLanguagePack(const LanguagePack& pack);

    /// Compression level for the F9 -> Archivos -> Comprimir a ZIP... feature, 0
    /// (sin comprimir/solo almacenar) to 9 (máxima), default 6.
    int compressionLevel() const;
    void setCompressionLevel(int level);

    QVector<UserMenuEntry> userMenuEntries() const;
    void setUserMenuEntries(const QVector<UserMenuEntry>& entries);

    /// Most-recently-visited directories per panel, newest first, capped at 20.
    QStringList directoryHistory(core::PanelSide side) const;
    void addToDirectoryHistory(core::PanelSide side, const QString& path);

    /// User-curated favorite directories (unlike history, these don't expire/get
    /// capped, and order is user-controlled by add/remove order).
    QStringList bookmarks() const;
    void addBookmark(const QString& path);
    void removeBookmark(const QString& path);

private:
    // mutable: QSettings' read-only accessors (beginReadArray etc.) aren't const-qualified
    // in the Qt API even though logically they don't mutate persisted state.
    mutable QSettings m_settings{ QStringLiteral("RayoCommander"), QStringLiteral("RayoCommander") };
};

} // namespace rc::settings
