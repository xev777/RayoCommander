// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "ui/theme/Theme.h"

#include <QWidget>

class QComboBox;

namespace rc::ui {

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

signals:
    void driveSelected(const QString& rootPath);

private:
    void refresh();

    QComboBox* m_combo;
};

} // namespace rc::ui
