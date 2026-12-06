// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/RemoteCopyDialog.h"
#include "ui/HelpDialog.h"

#include "filesystem/ErrorMessages.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QProcess>
#include <QSet>
#include <QPushButton>
#include <QSpinBox>
#include <QStandardPaths>
#include <QVBoxLayout>

namespace rc::ui {

using operations::RemoteProtocol;

namespace {

/// A file name taken from a server's listing or typed path must be a plain name: anything
/// with a separator, "..", or a drive/stream colon could write outside the destination.
bool isSafeLocalName(const QString& name) {
    return !name.isEmpty() && name != QLatin1String(".") && name != QLatin1String("..")
           && !name.contains(QLatin1Char('/')) && !name.contains(QLatin1Char('\\')) && !name.contains(QLatin1Char(':'))
           && !name.contains(QChar(0));
}

QString lastSegment(const QString& path) {
    QString p = path;
    while (p.endsWith(QLatin1Char('/')))
        p.chop(1);
    return p.mid(p.lastIndexOf(QLatin1Char('/')) + 1);
}

QString withTrailingSlash(QString path) {
    if (!path.startsWith(QLatin1Char('/')))
        path.prepend(QLatin1Char('/'));
    if (!path.endsWith(QLatin1Char('/')))
        path.append(QLatin1Char('/'));
    return path;
}

} // namespace

RemoteCopyDialog::RemoteCopyDialog(const QString& localDir, const QStringList& uploadFiles, QWidget* parent)
    : QDialog(parent), m_localDir(localDir), m_uploadFiles(uploadFiles) {
    setWindowTitle(tr("Copiar desde/hacia servidor"));
    resize(720, 620);

    m_protocol = new QComboBox(this);
    m_protocol->addItem(QStringLiteral("FTP"), static_cast<int>(RemoteProtocol::Ftp));
    m_protocol->addItem(tr("FTPS (FTP con TLS)"), static_cast<int>(RemoteProtocol::Ftps));
    m_protocol->addItem(tr("SFTP (clave SSH)"), static_cast<int>(RemoteProtocol::Sftp));
    m_host = new QLineEdit(this);
    m_port = new QSpinBox(this);
    m_port->setRange(1, 65535);
    m_port->setValue(21);
    m_user = new QLineEdit(this);
    m_user->setPlaceholderText(tr("vacío = anónimo (solo FTP/FTPS)"));
    m_password = new QLineEdit(this);
    m_password->setEchoMode(QLineEdit::Password);
    m_password->setToolTip(tr("No se guarda en ningún lado y se pasa a curl por stdin, no por la línea de comandos."));
    m_remotePath = new QLineEdit(QStringLiteral("/"), this);
    m_direction = new QComboBox(this);
    m_direction->addItem(tr("Descargar a la carpeta del panel activo"));
    m_direction->addItem(tr("Subir la selección del panel activo (%1 elemento(s))").arg(m_uploadFiles.size()));
    m_overwrite = new QCheckBox(tr("Sobrescribir archivos locales existentes (al descargar)"), this);

    auto* form = new QFormLayout;
    form->addRow(tr("Protocolo"), m_protocol);
    form->addRow(tr("Servidor"), m_host);
    form->addRow(tr("Puerto"), m_port);
    form->addRow(tr("Usuario"), m_user);
    form->addRow(tr("Contraseña"), m_password);
    form->addRow(tr("Ruta remota"), m_remotePath);
    form->addRow(tr("Acción"), m_direction);
    form->addRow(QString(), m_overwrite);

    m_listButton = new QPushButton(tr("Listar carpeta remota"), this);
    m_listButton->setAutoDefault(false);
    m_listButton->setToolTip(tr("Solo FTP/FTPS. Selecciona abajo los archivos a descargar (varios con Ctrl/Mayús)."));
    m_remoteList = new QListWidget(this);
    m_remoteList->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_log = new QPlainTextEdit(this);
    m_log->setReadOnly(true);
    m_log->setMaximumBlockCount(2000);

    m_startButton = new QPushButton(tr("Copiar"), this);
    m_startButton->setDefault(true); // Enter starts the copy
    m_cancelButton = new QPushButton(tr("Cerrar"), this);
    m_cancelButton->setAutoDefault(false);
    auto* buttons = new QHBoxLayout;
    buttons->addWidget(HelpDialog::addHelpButton(this, QStringLiteral("remote")));
    buttons->addStretch();
    buttons->addWidget(m_startButton);
    buttons->addWidget(m_cancelButton);

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addWidget(m_listButton);
    layout->addWidget(m_remoteList, 1);
    layout->addWidget(m_log, 1);
    layout->addLayout(buttons);

    connect(m_protocol, &QComboBox::currentIndexChanged, this, &RemoteCopyDialog::onProtocolChanged);
    connect(m_listButton, &QPushButton::clicked, this, &RemoteCopyDialog::listRemote);
    connect(m_startButton, &QPushButton::clicked, this, &RemoteCopyDialog::start);
    connect(m_cancelButton, &QPushButton::clicked, this, [this]() {
        if (m_process) {
            m_cancelled = true;
            m_queue.clear();
            m_process->kill();
        } else {
            reject();
        }
    });
    onProtocolChanged();
}

RemoteCopyDialog::~RemoteCopyDialog() {
    if (m_process) {
        m_process->disconnect(this);
        m_process->kill();
        m_process->waitForFinished(2000);
    }
}

operations::RemoteTarget RemoteCopyDialog::target() const {
    operations::RemoteTarget t;
    t.protocol = static_cast<RemoteProtocol>(m_protocol->currentData().toInt());
    t.host = m_host->text().trimmed();
    t.port = m_port->value();
    t.user = m_user->text().trimmed();
    return t;
}

QString RemoteCopyDialog::curlPath() const {
#ifdef Q_OS_WIN
    const QString sys = QDir(qEnvironmentVariable("SystemRoot", QStringLiteral("C:/Windows"))).filePath(QStringLiteral("System32/curl.exe"));
    return QFileInfo::exists(sys) ? sys : QString();
#else
    return QStandardPaths::findExecutable(QStringLiteral("curl"));
#endif
}

QString RemoteCopyDialog::scpPath() const {
#ifdef Q_OS_WIN
    const QString sys = QDir(qEnvironmentVariable("SystemRoot", QStringLiteral("C:/Windows")))
                            .filePath(QStringLiteral("System32/OpenSSH/scp.exe"));
    return QFileInfo::exists(sys) ? sys : QString();
#else
    return QStandardPaths::findExecutable(QStringLiteral("scp"));
#endif
}

void RemoteCopyDialog::onProtocolChanged() {
    const auto proto = static_cast<RemoteProtocol>(m_protocol->currentData().toInt());
    m_port->setValue(operations::defaultPort(proto));
    const bool sftp = proto == RemoteProtocol::Sftp;
    m_password->setEnabled(!sftp);
    m_listButton->setEnabled(!sftp);
    if (sftp)
        m_password->clear();
}

void RemoteCopyDialog::log(const QString& line) {
    m_log->appendPlainText(line);
}

void RemoteCopyDialog::setBusy(bool busy) {
    for (QWidget* w : { static_cast<QWidget*>(m_protocol), static_cast<QWidget*>(m_host), static_cast<QWidget*>(m_port),
                        static_cast<QWidget*>(m_user), static_cast<QWidget*>(m_password),
                        static_cast<QWidget*>(m_remotePath), static_cast<QWidget*>(m_direction),
                        static_cast<QWidget*>(m_startButton), static_cast<QWidget*>(m_listButton) })
        w->setEnabled(!busy);
    if (!busy)
        onProtocolChanged(); // restores the SFTP-specific disabled fields
    m_cancelButton->setText(busy ? tr("Cancelar") : tr("Cerrar"));
}

void RemoteCopyDialog::listRemote() {
    const auto t = target();
    const QString curl = curlPath();
    if (curl.isEmpty()) {
        log(tr("No se encontró curl en el sistema."));
        return;
    }
    const auto url = operations::buildUrl(t, withTrailingSlash(m_remotePath->text().trimmed()));
    const auto cfg = url ? operations::buildCurlListConfig(t.protocol, *url, t.user, m_password->text()) : std::nullopt;
    if (!cfg) {
        log(tr("Datos de conexión no válidos (servidor, usuario o ruta)."));
        return;
    }
    m_remoteList->clear();
    m_listOutput.clear();
    m_listing = true;
    m_cancelled = false;
    m_current = Job{ curl, { QStringLiteral("--config"), QStringLiteral("-") }, *cfg, QString(), tr("Listado"), QString(), QString() };
    m_queue.clear();
    log(tr("Listando %1 …").arg(*url));
    setBusy(true);
    m_process = new QProcess(this);
    connect(m_process, &QProcess::readyReadStandardOutput, this, [this]() { m_listOutput += m_process->readAllStandardOutput(); });
    connect(m_process, &QProcess::finished, this, [this](int code, QProcess::ExitStatus st) {
        finishJob(code, st != QProcess::NormalExit);
    });
    m_process->start(m_current.program, m_current.args);
    m_process->write(m_current.stdinData);
    m_process->closeWriteChannel();
}

void RemoteCopyDialog::start() {
    const auto t = target();
    const bool upload = m_direction->currentIndex() == 1;
    const bool sftp = t.protocol == RemoteProtocol::Sftp;
    const QString program = sftp ? scpPath() : curlPath();
    if (program.isEmpty()) {
        log(sftp ? tr("No se encontró scp (cliente OpenSSH). Instálalo desde 'Características opcionales' de Windows.")
                 : tr("No se encontró curl en el sistema."));
        return;
    }
    const QString remote = m_remotePath->text().trimmed();
    m_queue.clear();
    m_done = m_failed = 0;
    m_cancelled = false;
    m_listing = false;

    const auto addJob = [&](const QString& remoteFile, const QString& localName, const QString& localSource) {
        Job job;
        job.program = program;
        job.workingDir = m_localDir;
        if (sftp) {
            const auto args = operations::buildScpArguments(t, remoteFile, QStringLiteral("./") + localName, upload);
            if (!args) {
                log(tr("Datos no válidos para %1 (servidor, usuario o ruta).").arg(localName));
                ++m_failed;
                return;
            }
            job.args = *args;
            if (!upload)
                job.finalFile = QDir(m_localDir).filePath(localName);
        } else {
            const auto url = operations::buildUrl(t, remoteFile);
            const QString local = upload ? localSource : QDir(m_localDir).filePath(localName) + QStringLiteral(".rcpart");
            const auto cfg = url ? operations::buildCurlConfig(t.protocol, *url, t.user, m_password->text(), local, upload)
                                 : std::nullopt;
            if (!cfg) {
                log(tr("Datos no válidos para %1 (servidor, usuario, contraseña o ruta).").arg(localName));
                ++m_failed;
                return;
            }
            job.args = { QStringLiteral("--config"), QStringLiteral("-") };
            job.stdinData = *cfg;
            if (!upload) {
                job.partFile = local;
                job.finalFile = QDir(m_localDir).filePath(localName);
            }
        }
        job.label = (upload ? QStringLiteral("↑ ") : QStringLiteral("↓ ")) + localName;
        m_queue.enqueue(job);
    };

    if (upload) {
        if (m_uploadFiles.isEmpty()) {
            log(tr("No hay nada seleccionado en el panel activo."));
            return;
        }
        const QString dir = withTrailingSlash(remote);
        for (const QString& path : m_uploadFiles) {
            const QFileInfo info(path);
            if (info.isDir()) {
                log(tr("Carpeta omitida (solo se copian archivos): %1").arg(info.fileName()));
                continue;
            }
            if (!isSafeLocalName(info.fileName())) {
                log(tr("Nombre no admitido, omitido: %1").arg(info.fileName()));
                continue;
            }
            addJob(dir + info.fileName(), info.fileName(), info.absoluteFilePath());
        }
    } else {
        QStringList remoteFiles;
        const auto selected = m_remoteList->selectedItems();
        if (!selected.isEmpty()) {
            const QString dir = withTrailingSlash(remote);
            for (auto* item : selected)
                remoteFiles << dir + item->text();
        } else if (!remote.isEmpty() && !remote.endsWith(QLatin1Char('/'))) {
            remoteFiles << remote;
        } else {
            log(tr("Indica la ruta de un archivo, o lista la carpeta y selecciona archivos."));
            return;
        }
        for (const QString& rf : remoteFiles) {
            const QString name = lastSegment(rf);
            if (!isSafeLocalName(name)) {
                log(tr("Nombre remoto no admitido, omitido: %1").arg(name));
                continue;
            }
            if (!m_overwrite->isChecked() && QFileInfo::exists(QDir(m_localDir).filePath(name))) {
                log(tr("Ya existe, omitido: %1").arg(name));
                continue;
            }
            addJob(rf, name, QString());
        }
    }
    if (m_queue.isEmpty()) {
        log(tr("Nada que copiar."));
        return;
    }
    setBusy(true);
    runNext();
}

void RemoteCopyDialog::runNext() {
    if (m_queue.isEmpty()) {
        log(tr("Terminado: %1 correcto(s), %2 con error.").arg(m_done).arg(m_failed));
        setBusy(false);
        return;
    }
    m_current = m_queue.dequeue();
    log(m_current.label + QStringLiteral(" …"));
    m_process = new QProcess(this);
    m_process->setWorkingDirectory(m_current.workingDir);
    m_process->setProcessChannelMode(QProcess::MergedChannels);
    connect(m_process, &QProcess::finished, this, [this](int code, QProcess::ExitStatus st) {
        finishJob(code, st != QProcess::NormalExit);
    });
    m_process->start(m_current.program, m_current.args);
    if (!m_current.stdinData.isEmpty())
        m_process->write(m_current.stdinData);
    m_process->closeWriteChannel();
}

void RemoteCopyDialog::finishJob(int exitCode, bool crashed) {
    QProcess* proc = m_process;
    m_process = nullptr;
    const QString output = proc ? QString::fromLocal8Bit(proc->readAll()).trimmed() : QString();
    const QString errText = proc ? QString::fromLocal8Bit(proc->readAllStandardError()).trimmed() : QString();
    if (proc)
        proc->deleteLater();

    if (m_listing) {
        m_listing = false;
        setBusy(false);
        if (crashed || exitCode != 0) {
            log(tr("No se pudo listar (código %1). %2").arg(exitCode).arg(errText.left(300)));
            return;
        }
        const QStringList names = QString::fromUtf8(m_listOutput).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        for (const QString& n : names)
            m_remoteList->addItem(n.trimmed());
        m_remoteList->setFocus(); // arrow keys pick files; Enter copies them
        log(tr("%1 elemento(s). Las carpetas no se pueden descargar; elige archivos.").arg(names.size()));
        return;
    }

    const bool ok = !crashed && exitCode == 0 && !m_cancelled;
    if (!m_current.partFile.isEmpty()) {
        if (ok) {
            QFile::remove(m_current.finalFile);
            if (!QFile::rename(m_current.partFile, m_current.finalFile))
                log(tr("  no se pudo renombrar el archivo descargado"));
        } else {
            QFile::remove(m_current.partFile); // never leave a truncated download behind
        }
    }
    if (m_cancelled) {
        log(tr("Cancelado."));
        setBusy(false);
        return;
    }
    if (ok) {
        ++m_done;
        log(tr("  correcto"));
    } else {
        ++m_failed;
        const bool sftp = static_cast<RemoteProtocol>(m_protocol->currentData().toInt()) == RemoteProtocol::Sftp;
        const QString friendly = sftp ? filesystem::explainScpFailure(exitCode, output) : filesystem::explainCurlExit(exitCode);
        log(friendly.isEmpty() ? tr("  error (código %1) %2").arg(exitCode).arg(output.left(300))
                               : tr("  error: %1 (código %2)").arg(friendly).arg(exitCode));
    }
    runNext();
}

} // namespace rc::ui
