// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/ShareService.h"

#include <QDesktopServices>
#include <QDir>
#include <QLocale>
#include <QMessageBox>
#include <QPointer>
#include <QPushButton>
#include <QUrl>

namespace rc::ui {

using namespace rc::share;

ShareService::ShareService(QWidget* window)
    : QObject(window), m_window(window), m_receiver(&m_store), m_discovery(&m_store) {
    connect(&m_receiver, &ShareReceiver::incomingSession, this, &ShareService::onIncoming);
    // Off by default: nothing listens until the user has turned receiving on (a remembered choice).
    if (m_store.receiveEnabled() && !setReceiving(true))
        m_store.setReceiveEnabled(false);
}

bool ShareService::setReceiving(bool on) {
    if (on) {
        if (!m_receiver.start())
            return false;
        m_discovery.start(m_receiver.port());
    } else {
        m_receiver.stop();
        if (m_browsers > 0)
            m_discovery.start(0); // keep listening for the "Send to" list, but stop announcing
        else
            m_discovery.stop();
    }
    m_store.setReceiveEnabled(on);
    return true;
}

void ShareService::beginBrowsing() {
    ++m_browsers;
    if (!receiving())
        m_discovery.start(0);
}

void ShareService::endBrowsing() {
    if (m_browsers > 0)
        --m_browsers;
    if (m_browsers == 0 && !receiving())
        m_discovery.stop();
}

void ShareService::onIncoming(ReceiverSession* session) {
    // Pairing: a new device wants to be trusted. Show its one-time code; the other user types it there.
    connect(session, &ReceiverSession::pairingCode, this, [this, session](const QString& peerName, const QString& code) {
        auto* box = new QMessageBox(QMessageBox::Information, tr("Emparejar equipo"),
                                    tr("«%1» quiere enviarte archivos y aún no está emparejado.\n\n"
                                       "Escribe este código en ese equipo (vale una sola vez):\n\n%2\n\n"
                                       "Si no esperabas esto, pulsa Cancelar.")
                                        .arg(peerName, code),
                                    QMessageBox::Cancel, m_window);
        box->setAttribute(Qt::WA_DeleteOnClose);
        box->setWindowModality(Qt::NonModal);
        QFont font = box->font();
        font.setPointSize(font.pointSize() + 1);
        box->setFont(font);
        connect(box, &QDialog::rejected, session, [session]() { session->cancel(); });
        connect(session, &ReceiverSession::pairingFinished, box, &QObject::deleteLater);
        connect(session, &ReceiverSession::finished, box, &QObject::deleteLater);
        box->show();
    });

    connect(session, &ReceiverSession::pairingFinished, this, [this](bool ok, const QString& peerName) {
        if (ok)
            emit statusMessage(tr("«%1» ya está emparejado: sus próximos envíos solo pedirán tu confirmación.").arg(peerName));
    });

    // An authenticated device offers files: nothing is written until the user says yes.
    const QPointer<ReceiverSession> guard(session);
    connect(session, &ReceiverSession::offerReceived, this,
            [this, guard](const QString& peerName, const QVector<ShareFile>& files, qint64 total) {
                if (!guard)
                    return;
                const QString destDir = m_store.receiveDirectory();
                QMessageBox box(QMessageBox::Question, tr("Archivos entrantes"),
                                tr("«%1» quiere enviarte %2 archivo(s), %3.\n\nSe guardarán en:\n%4")
                                    .arg(peerName)
                                    .arg(files.size())
                                    .arg(QLocale().formattedDataSize(total))
                                    .arg(QDir::toNativeSeparators(destDir)),
                                QMessageBox::NoButton, m_window);
                QPushButton* accept = box.addButton(tr("Aceptar"), QMessageBox::AcceptRole);
                box.addButton(tr("Rechazar"), QMessageBox::RejectRole);
                box.setDefaultButton(accept);
                // The session may time out while the prompt is open; then there is nothing left to answer.
                connect(guard.data(), &ReceiverSession::finished, &box, &QDialog::reject);
                box.exec();
                if (!guard)
                    return;
                if (box.clickedButton() == accept)
                    guard->accept(destDir);
                else
                    guard->reject();
            });

    connect(session, &ReceiverSession::progress, this, [this](qint64 done, qint64 total, const QString& file) {
        const int percent = total > 0 ? int(done * 100 / total) : 0;
        emit statusMessage(tr("Recibiendo… %1 % — %2").arg(percent).arg(file));
    });

    connect(session, &ReceiverSession::finished, this, [this](bool ok, const QString& message, const QStringList& saved) {
        emit statusMessage(message);
        if (ok && !saved.isEmpty()) {
            emit filesReceived(m_store.receiveDirectory());
            auto* box = new QMessageBox(QMessageBox::Information, tr("Archivos recibidos"), message, QMessageBox::NoButton, m_window);
            box->setAttribute(Qt::WA_DeleteOnClose);
            QPushButton* open = box->addButton(tr("Abrir carpeta"), QMessageBox::ActionRole);
            box->addButton(tr("Cerrar"), QMessageBox::RejectRole);
            const QString dir = m_store.receiveDirectory();
            connect(open, &QPushButton::clicked, box, [dir]() { QDesktopServices::openUrl(QUrl::fromLocalFile(dir)); });
            box->setWindowModality(Qt::NonModal);
            box->show();
        }
    });
}

} // namespace rc::ui
