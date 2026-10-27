// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/DriveBar.h"
#include "ui/VolumeMonitor.h"

#include <QAbstractItemView>
#include <QComboBox>
#include <QHBoxLayout>
#include <QLocale>
#include <QMouseEvent>
#include <QSignalBlocker>
#include <QPainter>
#include <QTimer>
#include <QToolTip>

namespace rc::ui {

CapacityIndicator::CapacityIndicator(QWidget* parent) : QWidget(parent) {
    setFixedWidth(46);
    setMinimumHeight(10);
    setCursor(Qt::PointingHandCursor);
}

void CapacityIndicator::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && rect().contains(event->pos()))
        emit clicked();
    QWidget::mouseReleaseEvent(event);
}

void CapacityIndicator::setTheme(const Theme& theme) {
    m_trackColor = theme.menuBackground.darker(120);
    m_borderColor = theme.menuForeground;
    update();
}

void CapacityIndicator::setUsage(qint64 usedBytes, qint64 totalBytes) {
    m_usedBytes = usedBytes;
    m_totalBytes = totalBytes;
    m_hasData = totalBytes > 0;
    const double fraction = m_hasData ? double(usedBytes) / double(totalBytes) : 0.0;
    setToolTip(m_hasData ? tr("%1 usados de %2 (%3%)")
                                .arg(QLocale().formattedDataSize(usedBytes), QLocale().formattedDataSize(totalBytes))
                                .arg(qRound(fraction * 100.0))
                          : QString());
    if (m_hasData)
        setToolTip(toolTip() + tr("\nClic para analizar el espacio en disco"));
    update();
}

void CapacityIndicator::clear() {
    m_hasData = false;
    setToolTip(QString());
    update();
}

void CapacityIndicator::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    const QRectF track = rect().adjusted(1, 2, -1, -2);
    painter.setPen(Qt::NoPen);
    painter.setBrush(m_trackColor);
    painter.drawRoundedRect(track, 2, 2);

    if (m_hasData && m_totalBytes > 0) {
        const double fraction = qBound(0.0, double(m_usedBytes) / double(m_totalBytes), 1.0);
        // Same green/yellow/red "how full is this" convention Explorer/Finder already
        // use, so it reads at a glance without needing its own legend.
        const QColor fillColor = fraction >= 0.9 ? QColor(0xE0, 0x31, 0x31)
                                 : fraction >= 0.7 ? QColor(0xF5, 0xA6, 0x23)
                                                    : QColor(0x37, 0xB2, 0x4D);
        QRectF fillRect = track;
        fillRect.setWidth(track.width() * fraction);
        if (fillRect.width() > 0.5) {
            painter.setBrush(fillColor);
            painter.drawRoundedRect(fillRect, 2, 2);
        }
    }

    painter.setPen(m_borderColor);
    painter.setBrush(Qt::NoBrush);
    painter.drawRoundedRect(track, 2, 2);
}

DriveBar::DriveBar(QWidget* parent) : QWidget(parent) {
    m_combo = new QComboBox(this);
    m_combo->setToolTip(tr("Unidades de disco -- se actualiza sola al conectar/quitar una memoria USB."));
    m_capacity = new CapacityIndicator(this);
    connect(m_capacity, &CapacityIndicator::clicked, this, &DriveBar::usageClicked);

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_combo, 1);
    layout->addWidget(m_capacity);

    connect(m_combo, &QComboBox::activated, this, [this](int index) {
        const QString path = m_combo->itemData(index).toString();
        if (!path.isEmpty()) {
            emit driveSelected(path);
            updateCapacityIndicator();
        }
    });

    // No polling of our own: one shared background monitor tells every drive bar when something
    // changed (see VolumeMonitor), so no tab ever queries the volumes on the UI thread.
    connect(&VolumeMonitor::instance(), &VolumeMonitor::changed, this, &DriveBar::refresh);
    refresh();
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
    m_capacity->setTheme(theme);
}

void DriveBar::setCurrentPath(const QString& path) {
    m_currentPath = path;
    const VolumeInfo* volume = VolumeMonitor::instance().volumeFor(path);
    if (!volume)
        return;
    const int index = m_combo->findData(volume->rootPath);
    if (index >= 0 && index != m_combo->currentIndex()) {
        const QSignalBlocker blocker(m_combo); // programmatic: must not look like the user choosing a drive
        m_combo->setCurrentIndex(index);
    }
    updateCapacityIndicator();
}

void DriveBar::refresh() {
    if (m_combo->view()->isVisible())
        return; // don't rebuild out from under an open dropdown

    const QVector<VolumeInfo>& volumes = VolumeMonitor::instance().volumes();
    if (volumes.isEmpty())
        return; // first scan not finished yet: keep what is shown

    // Free space on the shown drive changes far more often than the set of drives, so the capacity
    // bar is refreshed on every snapshot, not only when a drive is added or removed.
    updateCapacityIndicator();

    QStringList currentPaths;
    for (int i = 0; i < m_combo->count(); ++i)
        currentPaths << m_combo->itemData(i).toString();

    QStringList freshPaths;
    for (const VolumeInfo& v : volumes)
        freshPaths << v.rootPath;
    freshPaths.sort();

    if (freshPaths == currentPaths)
        return; // nothing changed -- avoid flicker/resetting the current selection

    const QString previousPath = m_combo->currentData().toString();
    m_combo->clear();
    for (const VolumeInfo& v : volumes) {
        QString label = v.rootPath;
        if (!v.name.isEmpty() && v.name != label)
            label += QStringLiteral(" (%1)").arg(v.name);
        label += QStringLiteral(" — %1 libres").arg(QLocale().formattedDataSize(v.bytesAvailable));
        m_combo->addItem(label, v.rootPath);
    }

    const int previousIndex = m_combo->findData(previousPath);
    if (previousIndex >= 0)
        m_combo->setCurrentIndex(previousIndex);
    if (!m_currentPath.isEmpty())
        setCurrentPath(m_currentPath); // the panel's real location wins over whatever was selected before
    updateCapacityIndicator();
}

void DriveBar::updateCapacityIndicator() {
    const QString path = m_combo->currentData().toString();
    const VolumeInfo* volume = path.isEmpty() ? nullptr : VolumeMonitor::instance().volumeFor(path);
    if (!volume || volume->bytesTotal <= 0) {
        m_capacity->clear();
        return;
    }
    m_capacity->setUsage(volume->bytesTotal - volume->bytesAvailable, volume->bytesTotal);
}

} // namespace rc::ui
