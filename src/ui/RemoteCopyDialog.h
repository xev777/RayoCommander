// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "operations/RemoteCommand.h"

#include <QByteArray>
#include <QDialog>
#include <QQueue>
#include <QStringList>

class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QProcess;
class QPushButton;
class QSpinBox;
class QCheckBox;

namespace rc::ui {

/// "Copiar desde/hacia servidor": copies files between the active panel's folder and an
/// FTP / FTPS / SFTP server -- deliberately just file copy, not a remote panel. It drives
/// the OS's own tools (`curl` for FTP/FTPS, OpenSSH `scp` for SFTP) so no networking
/// library is bundled; the command lines come from operations/RemoteCommand (validated and
/// escaped there). Passwords are handed to curl through stdin, never argv, and are not
/// stored anywhere; SFTP uses SSH keys/agent only (no password prompts).
class RemoteCopyDialog : public QDialog {
    Q_OBJECT
public:
    /// `localDir`: the active panel's folder (download destination). `uploadFiles`: the
    /// active panel's selected paths (files only are sent; folders are skipped).
    RemoteCopyDialog(const QString& localDir, const QStringList& uploadFiles, QWidget* parent = nullptr);
    ~RemoteCopyDialog() override;

private:
    struct Job {
        QString program;
        QStringList args;
        QByteArray stdinData;
        QString workingDir;
        QString label;
        QString partFile;  // download: temp file renamed to finalFile on success
        QString finalFile;
    };

    operations::RemoteTarget target() const;
    QString curlPath() const;
    QString scpPath() const;
    void onProtocolChanged();
    void listRemote();
    void start();
    void runNext();
    void finishJob(int exitCode, bool crashed);
    void log(const QString& line);
    void setBusy(bool busy);

    QString m_localDir;
    QStringList m_uploadFiles;

    QComboBox* m_protocol;
    QLineEdit* m_host;
    QSpinBox* m_port;
    QLineEdit* m_user;
    QLineEdit* m_password;
    QLineEdit* m_remotePath;
    QComboBox* m_direction;
    QCheckBox* m_overwrite;
    QPushButton* m_listButton;
    QListWidget* m_remoteList;
    QPlainTextEdit* m_log;
    QPushButton* m_startButton;
    QPushButton* m_cancelButton;

    QQueue<Job> m_queue;
    Job m_current;
    QProcess* m_process = nullptr;
    QByteArray m_listOutput;
    bool m_listing = false;
    bool m_cancelled = false;
    int m_done = 0;
    int m_failed = 0;
};

} // namespace rc::ui
