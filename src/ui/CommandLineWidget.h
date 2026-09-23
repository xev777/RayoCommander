// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "ui/theme/Theme.h"

#include <QWidget>

class QLabel;
class QLineEdit;

namespace rc::ui {

/// The classic bottom command-line strip: "<path>> " prompt + an entry field. Enter runs
/// the typed text as a shell command (MainWindow::runShellCommand) in a real terminal --
/// cmd on Windows, Terminal.app on macOS, whichever's available on Linux -- rather than
/// trying to capture/replicate a shell's output inside the GUI.
class CommandLineWidget : public QWidget {
    Q_OBJECT
public:
    explicit CommandLineWidget(QWidget* parent = nullptr);

    void setPrompt(const QString& path);
    void setTheme(const Theme& theme);

signals:
    void commandEntered(const QString& command);

private:
    QLabel* m_promptLabel;
    QLineEdit* m_entry;
};

} // namespace rc::ui
