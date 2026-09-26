// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/TerminalPanel.h"

#include <QComboBox>
#include <QDir>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QProcess>
#include <QPushButton>
#include <QScrollBar>
#include <QVBoxLayout>

namespace rc::ui {

namespace {
// (label, shellId) -- shellId feeds shellProgram()/shellArguments() below, kept as plain
// data on the combo (Qt::UserRole) instead of re-parsing the visible label.
#if defined(Q_OS_WIN)
constexpr int kShellPowerShell = 0;
constexpr int kShellCmd = 1;
constexpr int kShellWsl = 2;
#else
constexpr int kShellBash = 0;
constexpr int kShellSh = 1;
#endif
} // namespace

TerminalPanel::TerminalPanel(QWidget* parent) : QWidget(parent) {
    m_shellCombo = new QComboBox(this);
#if defined(Q_OS_WIN)
    m_shellCombo->addItem(tr("PowerShell"), kShellPowerShell);
    m_shellCombo->addItem(tr("Símbolo del sistema (CMD)"), kShellCmd);
    m_shellCombo->addItem(tr("WSL"), kShellWsl);
#else
    m_shellCombo->addItem(tr("Bash"), kShellBash);
    m_shellCombo->addItem(tr("Sh"), kShellSh);
#endif
    connect(m_shellCombo, &QComboBox::activated, this, &TerminalPanel::restartShell);

    m_closeButton = new QPushButton(tr("Ocultar"), this);
    connect(m_closeButton, &QPushButton::clicked, this, &TerminalPanel::closeRequested);

    auto* topRow = new QHBoxLayout;
    topRow->addWidget(new QLabel(tr("Terminal:"), this));
    topRow->addWidget(m_shellCombo);
    topRow->addStretch(1);
    topRow->addWidget(m_closeButton);

    m_output = new QPlainTextEdit(this);
    m_output->setReadOnly(true);
    m_output->setMaximumBlockCount(5000); // caps memory on a very long-lived session
    QFont mono(QStringLiteral("Consolas"));
    mono.setStyleHint(QFont::Monospace);
    m_output->setFont(mono);

    m_input = new QLineEdit(this);
    m_input->setFont(mono);
    m_input->setPlaceholderText(tr("Escribe un comando y presiona Enter..."));
    m_input->installEventFilter(this);
    connect(m_input, &QLineEdit::returnPressed, this, [this]() {
        const QString command = m_input->text();
        if (command.isEmpty())
            return;
        m_history.push_back(command);
        m_historyIndex = m_history.size();
        appendOutput(QStringLiteral("> %1").arg(command));
        m_input->clear();
        sendCommand(command);
    });

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->addLayout(topRow);
    layout->addWidget(m_output, 1);
    layout->addWidget(m_input);

    setMinimumHeight(160);
}

TerminalPanel::~TerminalPanel() {
    if (m_process && m_process->state() != QProcess::NotRunning) {
        m_process->terminate();
        if (!m_process->waitForFinished(1000))
            m_process->kill();
    }
}

void TerminalPanel::setTheme(const Theme& theme) {
    m_output->setStyleSheet(QStringLiteral("QPlainTextEdit { background-color: %1; color: %2; }")
                                 .arg(theme.panelBackground.name(), theme.menuForeground.name()));
    m_input->setStyleSheet(QStringLiteral("QLineEdit { background-color: %1; color: %2; }")
                                .arg(theme.menuBackground.name(), theme.menuForeground.name()));
}

QString TerminalPanel::shellProgram() const {
#if defined(Q_OS_WIN)
    switch (m_shellCombo->currentData().toInt()) {
    case kShellCmd:
        return QStringLiteral("cmd.exe");
    case kShellWsl:
        return QStringLiteral("wsl.exe");
    default:
        return QStringLiteral("powershell.exe");
    }
#else
    return m_shellCombo->currentData().toInt() == kShellSh ? QStringLiteral("/bin/sh") : QStringLiteral("/bin/bash");
#endif
}

QStringList TerminalPanel::shellArguments() const {
#if defined(Q_OS_WIN)
    if (m_shellCombo->currentData().toInt() == kShellPowerShell)
        return { QStringLiteral("-NoLogo") };
    return {};
#else
    return {};
#endif
}

bool TerminalPanel::isShellRunning() const {
    return m_process && m_process->state() != QProcess::NotRunning;
}

void TerminalPanel::ensureStarted() {
    if (isShellRunning())
        return;

    delete m_process; // any previous, already-exited process object
    m_process = new QProcess(this);
    m_process->setProcessChannelMode(QProcess::MergedChannels);
    if (!m_pendingCwd.isEmpty() && QDir(m_pendingCwd).exists())
        m_process->setWorkingDirectory(m_pendingCwd);

    connect(m_process, &QProcess::readyRead, this,
            [this]() { appendOutput(QString::fromLocal8Bit(m_process->readAll())); });
    connect(m_process, &QProcess::finished, this, [this](int, QProcess::ExitStatus) {
        appendOutput(tr("[proceso terminado -- escribe un comando para abrir uno nuevo]"));
    });
    connect(m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError) {
        appendOutput(tr("[no se pudo iniciar \"%1\"]").arg(shellProgram()));
    });

    m_process->start(shellProgram(), shellArguments());
}

void TerminalPanel::restartShell() {
    if (m_process && m_process->state() != QProcess::NotRunning) {
        m_process->terminate();
        if (!m_process->waitForFinished(1000))
            m_process->kill();
    }
    m_output->clear();
    ensureStarted();
}

void TerminalPanel::syncPath(const QString& path) {
    m_pendingCwd = path;
    if (!isShellRunning())
        return; // don't spawn a shell just to cd it -- only once something's actually running
    sendCommand(quotedCdCommand(path));
}

QString TerminalPanel::quotedCdCommand(const QString& path) const {
#if defined(Q_OS_WIN)
    if (m_shellCombo->currentData().toInt() == kShellCmd) {
        // NTFS forbids '"' in a file/folder name, so a plain double-quoted argument can't
        // be broken out of here (cmd.exe also has no "$(...)"-style command substitution
        // to worry about inside one). cmd.exe's own %VAR%-expansion still applies to
        // whatever text sits between the quotes, same as it would if you typed this line
        // yourself -- a folder literally named e.g. "%TEMP%" would `cd` to the environment
        // variable's value instead, but that's a navigation mix-up, not code execution.
        return QStringLiteral("cd /d \"%1\"").arg(path);
    }
    // PowerShell and wsl.exe (which pipes this straight to the Linux shell running inside
    // it, typically bash) BOTH interpolate "$(...)" command substitutions even inside a
    // *double*-quoted string -- a folder named e.g. "$(calc.exe)" would otherwise run
    // arbitrary code the instant the panel synced to it, no double quote required to
    // "break out". A single-quoted string is never interpolated by either shell, so that's
    // used instead; PowerShell escapes an embedded single quote by doubling it, exactly
    // like the POSIX convention used below for bash/sh.
    QString quoted = path;
    quoted.replace(QLatin1Char('\''), QStringLiteral("''"));
    return QStringLiteral("cd '%1'").arg(quoted);
#else
    // POSIX single-quote escaping: close the quote, emit an escaped literal quote, reopen
    // it. Like PowerShell's single-quoted strings, bash/sh never interpolate "$(...)" (or
    // "`...`") inside single quotes, which is what actually matters here -- double quotes
    // would still let a maliciously-named directory run arbitrary commands.
    QString quoted = path;
    quoted.replace(QLatin1Char('\''), QStringLiteral("'\\''"));
    return QStringLiteral("cd '%1'").arg(quoted);
#endif
}

void TerminalPanel::sendCommand(const QString& command) {
    ensureStarted();
    if (m_process)
        m_process->write((command + QStringLiteral("\n")).toUtf8());
}

void TerminalPanel::appendOutput(const QString& text) {
    if (text.isEmpty())
        return;
    m_output->moveCursor(QTextCursor::End);
    m_output->insertPlainText(text.endsWith(QLatin1Char('\n')) ? text : text + QLatin1Char('\n'));
    QScrollBar* bar = m_output->verticalScrollBar();
    bar->setValue(bar->maximum());
}

bool TerminalPanel::eventFilter(QObject* watched, QEvent* event) {
    if (watched == m_input && event->type() == QEvent::KeyPress) {
        auto* keyEvent = static_cast<QKeyEvent*>(event);
        if ((keyEvent->key() == Qt::Key_Up || keyEvent->key() == Qt::Key_Down) && !m_history.isEmpty()) {
            if (keyEvent->key() == Qt::Key_Up)
                m_historyIndex = qMax(0, m_historyIndex - 1);
            else
                m_historyIndex = qMin(m_history.size(), m_historyIndex + 1);
            m_input->setText(m_historyIndex < m_history.size() ? m_history[m_historyIndex] : QString());
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

} // namespace rc::ui
