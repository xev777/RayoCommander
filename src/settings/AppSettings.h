// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/PanelSide.h"

#include <QPair>
#include <QSettings>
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

    QVector<UserMenuEntry> userMenuEntries() const;
    void setUserMenuEntries(const QVector<UserMenuEntry>& entries);

    /// Most-recently-visited directories per panel, newest first, capped at 20.
    QStringList directoryHistory(core::PanelSide side) const;
    void addToDirectoryHistory(core::PanelSide side, const QString& path);

private:
    // mutable: QSettings' read-only accessors (beginReadArray etc.) aren't const-qualified
    // in the Qt API even though logically they don't mutate persisted state.
    mutable QSettings m_settings{ QStringLiteral("RayoCommander"), QStringLiteral("RayoCommander") };
};

} // namespace rc::settings
