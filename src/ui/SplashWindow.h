// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QWidget>

class QProgressBar;
#include <functional>

namespace rc::ui {

/// The ~3-second startup intro (fade in, hold, fade out) used across the Rayo* family --
/// same shape as RayoCopy's SplashWindow, reimplemented here in Qt: borderless,
/// translucent, a rounded blue-to-cyan panel with the app icon, name, and a short
/// subtitle, always on top and centered on the primary screen.
class SplashWindow : public QWidget {
    Q_OBJECT
public:
    explicit SplashWindow(QWidget* parent = nullptr);

    /// Shows the splash, fades it in/holds/fades it out, then closes it and calls
    /// onDone() -- the caller reveals the main window from that callback.
    void showThenClose(std::function<void()> onDone);

private:
    QProgressBar* m_bar = nullptr;
};

} // namespace rc::ui
