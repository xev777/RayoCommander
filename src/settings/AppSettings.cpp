// SPDX-License-Identifier: GPL-3.0-or-later
#include "settings/AppSettings.h"

namespace rc::settings {

using core::PanelSide;

namespace {
constexpr int kMaxHistoryEntries = 20;

QString historyKey(PanelSide side) {
    return side == PanelSide::Left ? QStringLiteral("directoryHistory/left")
                                    : QStringLiteral("directoryHistory/right");
}
} // namespace

int AppSettings::copyThreadCount() const {
    return m_settings.value(QStringLiteral("copy/threadCount"), 0).toInt();
}

void AppSettings::setCopyThreadCount(int count) {
    m_settings.setValue(QStringLiteral("copy/threadCount"), count);
}

int AppSettings::copyOverwritePolicy() const {
    return m_settings.value(QStringLiteral("copy/overwritePolicy"), kCopyPolicyAsk).toInt();
}

void AppSettings::setCopyOverwritePolicy(int policy) {
    m_settings.setValue(QStringLiteral("copy/overwritePolicy"), policy);
}

QString AppSettings::themeId() const {
    return m_settings.value(QStringLiteral("ui/theme"), QStringLiteral("classic")).toString();
}

void AppSettings::setThemeId(const QString& id) {
    m_settings.setValue(QStringLiteral("ui/theme"), id);
}

bool AppSettings::showHiddenFiles() const {
    return m_settings.value(QStringLiteral("ui/showHiddenFiles"), false).toBool();
}

void AppSettings::setShowHiddenFiles(bool show) {
    m_settings.setValue(QStringLiteral("ui/showHiddenFiles"), show);
}

bool AppSettings::compactPanels() const {
    return m_settings.value(QStringLiteral("ui/compactPanels"), false).toBool();
}

void AppSettings::setCompactPanels(bool compact) {
    m_settings.setValue(QStringLiteral("ui/compactPanels"), compact);
}

QMap<QString, QString> AppSettings::keyRemaps() const {
    QMap<QString, QString> out;
    for (const QString& line : m_settings.value(QStringLiteral("keys/remaps")).toStringList()) {
        const qsizetype eq = line.indexOf(QLatin1Char('='));
        if (eq > 0)
            out.insert(line.left(eq), line.mid(eq + 1));
    }
    return out;
}

void AppSettings::setKeyRemaps(const QMap<QString, QString>& remaps) {
    QStringList lines;
    for (auto it = remaps.cbegin(); it != remaps.cend(); ++it)
        lines << it.key() + QLatin1Char('=') + it.value();
    if (lines.isEmpty())
        m_settings.remove(QStringLiteral("keys/remaps"));
    else
        m_settings.setValue(QStringLiteral("keys/remaps"), lines);
}

QString AppSettings::columnState(core::PanelSide side) const {
    return m_settings.value(side == core::PanelSide::Left ? QStringLiteral("columns/left") : QStringLiteral("columns/right")).toString();
}

void AppSettings::setColumnState(core::PanelSide side, const QString& state) {
    m_settings.setValue(side == core::PanelSide::Left ? QStringLiteral("columns/left") : QStringLiteral("columns/right"), state);
}

int AppSettings::panelFontDelta() const {
    return qBound(-3, m_settings.value(QStringLiteral("panels/fontDelta"), 0).toInt(), 8);
}

void AppSettings::setPanelFontDelta(int delta) {
    m_settings.setValue(QStringLiteral("panels/fontDelta"), qBound(-3, delta, 8));
}

bool AppSettings::toolbarLabels() const {
    return m_settings.value(QStringLiteral("toolbar/labels"), true).toBool();
}

void AppSettings::setToolbarLabels(bool on) {
    m_settings.setValue(QStringLiteral("toolbar/labels"), on);
}

QStringList AppSettings::hiddenToolbarButtons() const {
    return m_settings.value(QStringLiteral("toolbar/hidden")).toStringList();
}

void AppSettings::setHiddenToolbarButtons(const QStringList& keys) {
    if (keys.isEmpty())
        m_settings.remove(QStringLiteral("toolbar/hidden"));
    else
        m_settings.setValue(QStringLiteral("toolbar/hidden"), keys);
}

bool AppSettings::restoreSession() const {
    return m_settings.value(QStringLiteral("session/restore"), true).toBool();
}

void AppSettings::setRestoreSession(bool restore) {
    m_settings.setValue(QStringLiteral("session/restore"), restore);
}

QStringList AppSettings::sessionTabs(core::PanelSide side) const {
    return m_settings
        .value(side == core::PanelSide::Left ? QStringLiteral("session/leftTabs") : QStringLiteral("session/rightTabs"))
        .toStringList();
}

int AppSettings::sessionActiveTab(core::PanelSide side) const {
    return m_settings
        .value(side == core::PanelSide::Left ? QStringLiteral("session/leftActive") : QStringLiteral("session/rightActive"), 0)
        .toInt();
}

void AppSettings::saveSessionSide(core::PanelSide side, const QStringList& tabs, int activeTab) {
    const bool left = side == core::PanelSide::Left;
    m_settings.setValue(left ? QStringLiteral("session/leftTabs") : QStringLiteral("session/rightTabs"), tabs);
    m_settings.setValue(left ? QStringLiteral("session/leftActive") : QStringLiteral("session/rightActive"), activeTab);
}

QByteArray AppSettings::windowGeometry() const {
    return m_settings.value(QStringLiteral("session/geometry")).toByteArray();
}

void AppSettings::setWindowGeometry(const QByteArray& geometry) {
    m_settings.setValue(QStringLiteral("session/geometry"), geometry);
}

int AppSettings::viewMode(core::PanelSide side) const {
    const int mode = m_settings
                         .value(side == core::PanelSide::Left ? QStringLiteral("ui/viewMode/left")
                                                              : QStringLiteral("ui/viewMode/right"),
                                0)
                         .toInt();
    return (mode >= 0 && mode <= 3) ? mode : 0;
}

void AppSettings::setViewMode(core::PanelSide side, int mode) {
    m_settings.setValue(side == core::PanelSide::Left ? QStringLiteral("ui/viewMode/left")
                                                      : QStringLiteral("ui/viewMode/right"),
                        mode);
}

QString AppSettings::languageId() const {
    return m_settings.value(QStringLiteral("ui/language"), QStringLiteral("es")).toString();
}

void AppSettings::setLanguageId(const QString& id) {
    m_settings.setValue(QStringLiteral("ui/language"), id);
}

QVector<LanguagePack> AppSettings::languagePacks() const {
    QVector<LanguagePack> result;
    const int size = m_settings.beginReadArray(QStringLiteral("languagePacks"));
    for (int i = 0; i < size; ++i) {
        m_settings.setArrayIndex(i);
        result.push_back({ m_settings.value(QStringLiteral("label")).toString(),
                            m_settings.value(QStringLiteral("qmPath")).toString() });
    }
    m_settings.endArray();
    return result;
}

void AppSettings::addLanguagePack(const LanguagePack& pack) {
    QVector<LanguagePack> packs = languagePacks();
    for (const LanguagePack& existing : packs) {
        if (existing.qmPath == pack.qmPath)
            return; // already remembered
    }
    packs.push_back(pack);

    m_settings.beginWriteArray(QStringLiteral("languagePacks"));
    for (int i = 0; i < packs.size(); ++i) {
        m_settings.setArrayIndex(i);
        m_settings.setValue(QStringLiteral("label"), packs[i].label);
        m_settings.setValue(QStringLiteral("qmPath"), packs[i].qmPath);
    }
    m_settings.endArray();
}

int AppSettings::compressionLevel() const {
    return m_settings.value(QStringLiteral("archive/compressionLevel"), 6).toInt();
}

void AppSettings::setCompressionLevel(int level) {
    m_settings.setValue(QStringLiteral("archive/compressionLevel"), level);
}

QVector<UserMenuEntry> AppSettings::userMenuEntries() const {
    QVector<UserMenuEntry> result;
    const int size = m_settings.beginReadArray(QStringLiteral("userMenu"));
    for (int i = 0; i < size; ++i) {
        m_settings.setArrayIndex(i);
        result.push_back({ m_settings.value(QStringLiteral("label")).toString(),
                            m_settings.value(QStringLiteral("command")).toString() });
    }
    m_settings.endArray();
    return result;
}

void AppSettings::setUserMenuEntries(const QVector<UserMenuEntry>& entries) {
    m_settings.beginWriteArray(QStringLiteral("userMenu"));
    for (int i = 0; i < entries.size(); ++i) {
        m_settings.setArrayIndex(i);
        m_settings.setValue(QStringLiteral("label"), entries[i].label);
        m_settings.setValue(QStringLiteral("command"), entries[i].command);
    }
    m_settings.endArray();
}

QStringList AppSettings::bookmarks() const {
    return m_settings.value(QStringLiteral("bookmarks")).toStringList();
}

void AppSettings::addBookmark(const QString& path) {
    QStringList list = bookmarks();
    if (!list.contains(path)) {
        list.append(path);
        m_settings.setValue(QStringLiteral("bookmarks"), list);
    }
}

void AppSettings::removeBookmark(const QString& path) {
    QStringList list = bookmarks();
    if (list.removeAll(path) > 0)
        m_settings.setValue(QStringLiteral("bookmarks"), list);
}

QStringList AppSettings::directoryHistory(PanelSide side) const {
    return m_settings.value(historyKey(side)).toStringList();
}

void AppSettings::addToDirectoryHistory(PanelSide side, const QString& path) {
    QStringList history = directoryHistory(side);
    history.removeAll(path);
    history.prepend(path);
    while (history.size() > kMaxHistoryEntries)
        history.removeLast();
    m_settings.setValue(historyKey(side), history);
}

} // namespace rc::settings
