// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/DriveBar.h"

#include <QAbstractItemView>
#include <QComboBox>
#include <QHBoxLayout>
#include <QLocale>
#include <QStorageInfo>
#include <QTimer>

namespace rc::ui {

DriveBar::DriveBar(QWidget* parent) : QWidget(parent) {
    m_combo = new QComboBox(this);
    m_combo->setToolTip(tr("Unidades de disco -- se actualiza sola al conectar/quitar una memoria USB."));

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_combo);

    connect(m_combo, &QComboBox::activated, this, [this](int index) {
        const QString path = m_combo->itemData(index).toString();
        if (!path.isEmpty())
            emit driveSelected(path);
    });

    refresh();
    auto* timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, &DriveBar::refresh);
    timer->start(2000); // frequent enough to notice a just-plugged USB drive, cheap enough to poll
}

void DriveBar::setTheme(const Theme& theme) {
    // QComboBox { ... } only styles the closed box; without also styling
    // QComboBox QAbstractItemView (the actual popup list), the dropdown falls back to
    // the OS palette -- which on a dark desktop theme meant black text on a dark
    // background, unreadable regardless of which app theme was selected.
    m_combo->setStyleSheet(QStringLiteral("QComboBox { background-color: %1; color: %2; }"
                                           "QComboBox QAbstractItemView { background-color: %1; color: %2; "
                                           "selection-background-color: %3; selection-color: %4; }")
                                .arg(theme.menuBackground.name(), theme.menuForeground.name(),
                                     theme.selectionBackground.name(), theme.selectionForeground.name()));
    m_combo->setFont(theme.monospaceFont);
}

void DriveBar::refresh() {
    if (m_combo->view()->isVisible())
        return; // don't rebuild out from under an open dropdown

    QStringList currentPaths;
    for (int i = 0; i < m_combo->count(); ++i)
        currentPaths << m_combo->itemData(i).toString();

    QStringList freshPaths;
    const auto volumes = QStorageInfo::mountedVolumes();
    for (const QStorageInfo& info : volumes) {
        if (info.isValid() && info.isReady())
            freshPaths << info.rootPath();
    }
    freshPaths.sort();

    if (freshPaths == currentPaths)
        return; // nothing changed -- avoid flicker/resetting the current selection

    const QString previousPath = m_combo->currentData().toString();
    m_combo->clear();
    for (const QStorageInfo& info : volumes) {
        if (!info.isValid() || !info.isReady())
            continue;

        QString label = info.rootPath();
        if (!info.name().isEmpty() && info.name() != label)
            label += QStringLiteral(" (%1)").arg(info.name());
        label += QStringLiteral(" — %1 libres").arg(QLocale().formattedDataSize(info.bytesAvailable()));

        m_combo->addItem(label, info.rootPath());
    }

    const int previousIndex = m_combo->findData(previousPath);
    if (previousIndex >= 0)
        m_combo->setCurrentIndex(previousIndex);
}

} // namespace rc::ui
