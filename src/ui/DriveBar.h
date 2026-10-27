// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "ui/theme/Theme.h"

#include <QWidget>

class QComboBox;
class QLabel;

namespace rc::ui {

/// Small discrete used/free proportion bar shown next to a DriveBar's combo box --
/// "Indicadores visuales de capacidad" from the feature list: at a glance, is this drive
/// nearly full, without opening Propiedades or Espacio en disco. Green/yellow/red by how
/// full it is, same convention Explorer/Finder/most file managers already use, so it
/// reads instantly rather than needing its own legend.
class CapacityIndicator : public QWidget {
    Q_OBJECT
public:
    explicit CapacityIndicator(QWidget* parent = nullptr);

    void setTheme(const Theme& theme);
    void setUsage(qint64 usedBytes, qint64 totalBytes);
    void clear();

signals:
    void clicked();

protected:
    void paintEvent(QPaintEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

private:
    qint64 m_usedBytes = 0;
    qint64 m_totalBytes = 0;
    bool m_hasData = false;
    QColor m_trackColor;
    QColor m_borderColor;
};

/// A small drive/volume selector above each panel -- Windows drive letters, or mount
/// points on Linux/macOS -- refreshed on a timer via QStorageInfo::mountedVolumes(), so
/// a USB stick plugged in mid-session shows up without restarting. Deliberately a plain
/// combo box next to the panel rather than a Norton-Commander-style popup: the brief
/// asked for drives to be visible, not hidden behind a shortcut.
class DriveBar : public QWidget {
    Q_OBJECT
public:
    explicit DriveBar(QWidget* parent = nullptr);

    void setTheme(const Theme& theme);

    /// Points the drive selector (and the capacity bar) at the drive that holds `path` -- called whenever
    /// the panel navigates, so the combo never shows C: while the panel is listing D:. Does not emit
    /// driveSelected (that is only for the user picking a drive). Paths on no known drive (network
    /// shares) leave the selection as it is.
    void setCurrentPath(const QString& path);

signals:
    void driveSelected(const QString& rootPath);
    /// The green/yellow/red capacity bar was clicked: the owner opens the disk-space analyzer.
    void usageClicked();

private:
    void refresh();
    void updateCapacityIndicator();

    QComboBox* m_combo;
    CapacityIndicator* m_capacity;
    QString m_currentPath; // last location the panel reported; re-applied when the drive list is rebuilt
};

} // namespace rc::ui
