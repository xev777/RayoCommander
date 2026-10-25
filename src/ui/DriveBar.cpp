// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/DriveBar.h"

#include <QAbstractItemView>
#include <QComboBox>
#include <QHBoxLayout>
#include <QLocale>
#include <QMouseEvent>
#include <QPainter>
#include <QStorageInfo>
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
    m_capacity->setTheme(theme);
}

void DriveBar::refresh() {
    if (m_combo->view()->isVisible())
        return; // don't rebuild out from under an open dropdown

    // Independent of the rest of this method (which only rebuilds the combo when the
    // *set* of mounted volumes changes): free space on the currently-shown drive changes
    // far more often than that -- e.g. every F5 copy into it -- so the capacity bar needs
    // its own fresh QStorageInfo read every tick, not just when a drive is added/removed.
    updateCapacityIndicator();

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

void DriveBar::updateCapacityIndicator() {
    const QString path = m_combo->currentData().toString();
    if (path.isEmpty()) {
        m_capacity->clear();
        return;
    }
    const QStorageInfo info(path);
    if (!info.isValid() || !info.isReady() || info.bytesTotal() <= 0) {
        m_capacity->clear();
        return;
    }
    m_capacity->setUsage(info.bytesTotal() - info.bytesAvailable(), info.bytesTotal());
}

} // namespace rc::ui
