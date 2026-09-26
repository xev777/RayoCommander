// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "ui/theme/Theme.h"

#include <QWidget>

class QComboBox;
class QLineEdit;
class QPlainTextEdit;
class QProcess;
class QPushButton;

namespace rc::ui {

/// "Terminal contextual integrado": a collapsible bottom panel running a real,
/// persistent shell (not one-shot per command like CommandLineWidget's "type and Enter
/// opens a new terminal window" -- this stays open, keeps its own history/state, and
/// tracks the active panel's directory automatically as you navigate.
///
/// Not a full terminal emulator: input/output are piped through QProcess, not a real
/// PTY, so there's no ANSI color, no in-shell readline redraws, and full-screen TUI
/// programs (vim, htop, less) won't render correctly -- same fundamental limitation any
/// piped-stdio "terminal panel" has without a PTY library. What it *does* do well: run
/// real commands in a real, persistent shell and show their output, which is what
/// "incorpora un panel... que se sincroniza con la ruta navegada" actually asks for.
class TerminalPanel : public QWidget {
    Q_OBJECT
public:
    explicit TerminalPanel(QWidget* parent = nullptr);
    ~TerminalPanel() override;

    void setTheme(const Theme& theme);

    /// Starts the shell (if not already running) and sends a `cd` there. Called whenever
    /// the active panel navigates -- a no-op while the panel is hidden/never started, so
    /// switching directories in the main window doesn't spawn a shell process just to
    /// immediately `cd` it before anyone's looking.
    void syncPath(const QString& path);

    bool isShellRunning() const;

public slots:
    void ensureStarted();
    void restartShell(); // e.g. after switching the shell combo

private:
    void sendCommand(const QString& command);
    void appendOutput(const QString& text);
    QString shellProgram() const;
    QStringList shellArguments() const;
    /// Builds a `cd <path>` line quoted for whichever shell is currently selected, so a
    /// directory name containing that shell's own special characters can't inject extra
    /// commands into it -- see the .cpp for why this matters (PowerShell/bash both
    /// interpolate command substitutions inside a naively double-quoted string).
    QString quotedCdCommand(const QString& path) const;

    QComboBox* m_shellCombo;
    QPlainTextEdit* m_output;
    QLineEdit* m_input;
    QPushButton* m_closeButton;

    QProcess* m_process = nullptr;
    QString m_pendingCwd;
    QStringList m_history;
    int m_historyIndex = -1;

signals:
    void closeRequested();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
};

} // namespace rc::ui
