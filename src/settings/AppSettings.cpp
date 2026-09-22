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
