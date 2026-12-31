// SPDX-License-Identifier: GPL-3.0-or-later
#include "share/ShareReceiver.h"
#include "filesystem/PathUtils.h"
#include "share/ShareCrypto.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStorageInfo>

namespace rc::share {

namespace {
constexpr int kMaxActiveSessions = 4;
constexpr int kHandshakeTimeoutMs = 120 * 1000;
constexpr int kDecisionTimeoutMs = 180 * 1000;
constexpr int kStallTimeoutMs = 30 * 1000;

QByteArray json(const QJsonObject& object) {
    return QJsonDocument(object).toJson(QJsonDocument::Compact);
}
} // namespace

ReceiverSession::ReceiverSession(ShareStore* store, QTcpSocket* socket, QObject* parent)
    : QObject(parent), m_store(store), m_channel(new SecureChannel(socket, this)) {
    connect(m_channel, &SecureChannel::frame, this, &ReceiverSession::onFrame);
    connect(m_channel, &SecureChannel::protocolError, this, [this](const QString& reason) { fail(reason, false); });
    connect(m_channel, &SecureChannel::closed, this, [this]() {
        if (m_state != State::Finished)
            fail(tr("Se perdió la conexión con el otro equipo."), false);
        deleteLater();
    });
    m_timeout.setSingleShot(true);
    connect(&m_timeout, &QTimer::timeout, this, [this]() { fail(tr("Tiempo de espera agotado.")); });
    armTimeout(kHandshakeTimeoutMs);
}

void ReceiverSession::armTimeout(int ms) {
    m_timeout.start(ms);
}

void ReceiverSession::onFrame(FrameType type, const QByteArray& payload) {
    switch (m_state) {
    case State::WaitHello:
        if (type == FrameType::Hello)
            onHello(payload);
        else
            fail(tr("Conversación no válida."));
        break;
    case State::WaitProof:
        if (type == FrameType::Proof)
            onProof();
        else
            fail(tr("Conversación no válida."));
        break;
    case State::WaitOffer:
        if (type == FrameType::Offer)
            onOffer(payload);
        else
            fail(tr("Conversación no válida."));
        break;
    case State::WaitDecision:
        fail(tr("Conversación no válida."));
        break;
    case State::Receiving:
        switch (type) {
        case FrameType::FileStart: onFileStart(payload); break;
        case FrameType::FileData: onFileData(payload); break;
        case FrameType::FileEnd: onFileEnd(); break;
        case FrameType::Done: onDone(); break;
        default: fail(tr("Conversación no válida.")); break;
        }
        break;
    case State::Finished:
        break;
    }
}

void ReceiverSession::onHello(const QByteArray& payload) {
    const QJsonObject hello = QJsonDocument::fromJson(payload).object();
    const QString mode = hello.value(QStringLiteral("mode")).toString();
    m_peerId = hello.value(QStringLiteral("id")).toString();
    m_peerName = hello.value(QStringLiteral("name")).toString().left(60);
    const QByteArray clientNonce = QByteArray::fromHex(hello.value(QStringLiteral("nonce")).toString().toLatin1());
    if (m_peerId.isEmpty() || m_peerId.size() > 64 || clientNonce.size() != 16 || (mode != QLatin1String("auth") && mode != QLatin1String("pair"))) {
        fail(tr("Presentación no válida."));
        return;
    }
    if (m_peerName.isEmpty())
        m_peerName = tr("Equipo desconocido");

    const QByteArray serverNonce = randomBytes(16);
    const QString serverId = m_store->deviceId();
    const auto replyBase = [&](const QString& status) {
        return QJsonObject{ { QStringLiteral("status"), status },
                            { QStringLiteral("id"), serverId },
                            { QStringLiteral("name"), m_store->deviceName() },
                            { QStringLiteral("nonce"), QString::fromLatin1(serverNonce.toHex()) } };
    };

    if (mode == QLatin1String("auth")) {
        TrustedPeer peer;
        if (!m_store->findPeer(m_peerId, &peer)) {
            m_channel->send(FrameType::HelloReply, json(replyBase(QStringLiteral("unknown"))));
            fail(tr("«%1» intentó enviar archivos sin estar emparejado.").arg(m_peerName), false);
            return;
        }
        if (!peer.name.isEmpty())
            m_peerName = peer.name; // show the name given when paired, not whatever the peer claims now
        m_channel->send(FrameType::HelloReply, json(replyBase(QStringLiteral("ok"))));
        m_channel->setKey(sessionKey(peer.secret, clientNonce, serverNonce, m_peerId, serverId));
    } else {
        m_pairing = true;
        m_code = generatePairingCode();
        m_pairSecret = pairingSecret(m_code, clientNonce, serverNonce, m_peerId, serverId);
        m_channel->send(FrameType::HelloReply, json(replyBase(QStringLiteral("pair"))));
        m_channel->setKey(sessionKey(m_pairSecret, clientNonce, serverNonce, m_peerId, serverId));
        emit pairingCode(m_peerName, m_code);
    }
    m_state = State::WaitProof;
}

void ReceiverSession::onProof() {
    // The channel only delivers a frame whose tag verified, so a Proof means the peer knows the secret
    // (the pairing code, or the stored secret of a trusted device).
    if (m_pairing) {
        m_store->addOrUpdatePeer({ m_peerId, m_peerName, m_pairSecret });
        m_pairing = false;
        m_code.clear();
        emit pairingFinished(true, m_peerName);
    }
    m_channel->send(FrameType::Proof);
    m_state = State::WaitOffer;
    armTimeout(kHandshakeTimeoutMs);
}

void ReceiverSession::onOffer(const QByteArray& payload) {
    QString error;
    if (!decodeOffer(payload, &m_files, &m_totalBytes, &error)) {
        fail(error);
        return;
    }
    m_state = State::WaitDecision;
    armTimeout(kDecisionTimeoutMs);
    emit offerReceived(m_peerName, m_files, m_totalBytes);
}

void ReceiverSession::accept(const QString& destDir) {
    if (m_state != State::WaitDecision)
        return;
    if (!QDir().mkpath(destDir)) {
        reject(tr("No se pudo crear la carpeta de destino."));
        return;
    }
    const qint64 available = QStorageInfo(destDir).bytesAvailable();
    if (available >= 0 && m_totalBytes > available) {
        reject(tr("No hay espacio suficiente en el destino."));
        return;
    }
    m_destDir = QDir(destDir).absolutePath();
    m_state = State::Receiving;
    m_channel->send(FrameType::Accept);
    armTimeout(kStallTimeoutMs);
}

void ReceiverSession::reject(const QString& reason) {
    if (m_state == State::Finished)
        return;
    m_channel->send(FrameType::Reject, reason.toUtf8());
    finishWith(false, reason.isEmpty() ? tr("Rechazaste los archivos de «%1».").arg(m_peerName) : reason);
}

void ReceiverSession::cancel() {
    fail(tr("Recepción cancelada."));
}

void ReceiverSession::onFileStart(const QByteArray& payload) {
    if (m_currentFile.isOpen()) {
        fail(tr("Conversación no válida."));
        return;
    }
    const int index = QJsonDocument::fromJson(payload).object().value(QStringLiteral("i")).toInt(-1);
    if (index != m_currentIndex + 1 || index >= m_files.size()) {
        fail(tr("Conversación no válida."));
        return;
    }
    const ShareFile& file = m_files.at(index);
    if (!filesystem::isSafeExtractionPath(m_destDir, file.relPath)) {
        fail(tr("Ruta no segura rechazada: «%1».").arg(file.relPath));
        return;
    }
    const QString target = nonCollidingPath(m_destDir + QLatin1Char('/') + file.relPath);
    QDir().mkpath(QFileInfo(target).absolutePath());
    m_currentFile.setFileName(target);
    if (!m_currentFile.open(QIODevice::WriteOnly)) {
        fail(tr("No se pudo crear «%1».").arg(QDir::toNativeSeparators(target)));
        return;
    }
    m_currentIndex = index;
    m_currentReceived = 0;
    armTimeout(kStallTimeoutMs);
}

void ReceiverSession::onFileData(const QByteArray& payload) {
    if (!m_currentFile.isOpen()) {
        fail(tr("Conversación no válida."));
        return;
    }
    m_currentReceived += payload.size();
    if (m_currentReceived > m_files.at(m_currentIndex).size) {
        fail(tr("El otro equipo envió más datos de los anunciados."));
        return;
    }
    if (m_currentFile.write(payload) != payload.size()) {
        fail(tr("Error al escribir en el disco (¿está lleno?)."));
        return;
    }
    m_bytesDone += payload.size();
    emit progress(m_bytesDone, m_totalBytes, m_files.at(m_currentIndex).relPath);
    armTimeout(kStallTimeoutMs);
}

void ReceiverSession::onFileEnd() {
    if (!m_currentFile.isOpen() || m_currentReceived != m_files.at(m_currentIndex).size) {
        fail(tr("Un archivo llegó incompleto."));
        return;
    }
    m_currentFile.close();
    m_saved.push_back(m_currentFile.fileName());
    armTimeout(kStallTimeoutMs);
}

void ReceiverSession::onDone() {
    if (m_currentFile.isOpen() || m_currentIndex != m_files.size() - 1) {
        fail(tr("La transferencia terminó antes de tiempo."));
        return;
    }
    m_channel->send(FrameType::Done);
    finishWith(true, tr("Recibidos %1 archivos de «%2».").arg(m_files.size()).arg(m_peerName));
}

void ReceiverSession::fail(const QString& message, bool tellPeer) {
    if (m_state == State::Finished)
        return;
    if (m_currentFile.isOpen()) {
        const QString partial = m_currentFile.fileName();
        m_currentFile.close();
        QFile::remove(partial); // never leave a truncated file behind
    }
    if (m_pairing)
        emit pairingFinished(false, m_peerName);
    if (tellPeer)
        m_channel->send(FrameType::Error, message.toUtf8());
    finishWith(false, message);
}

void ReceiverSession::finishWith(bool ok, const QString& message) {
    if (m_state == State::Finished)
        return;
    m_state = State::Finished;
    m_timeout.stop();
    m_channel->close(); // flushes what is queued, then the socket's disconnect deletes the session
    emit finished(ok, message, m_saved);
}

// ---------------------------------------------------------------------------------------------------------

ShareReceiver::ShareReceiver(ShareStore* store, QObject* parent) : QObject(parent), m_store(store) {
    connect(&m_server, &QTcpServer::newConnection, this, &ShareReceiver::onNewConnection);
}

bool ShareReceiver::start() {
    if (m_server.isListening())
        return true;
    return m_server.listen(QHostAddress::Any, 0);
}

void ShareReceiver::stop() {
    m_server.close();
}

void ShareReceiver::onNewConnection() {
    while (QTcpSocket* socket = m_server.nextPendingConnection()) {
        if (m_active >= kMaxActiveSessions) {
            socket->abort();
            socket->deleteLater();
            continue;
        }
        auto* session = new ReceiverSession(m_store, socket, this);
        ++m_active;
        connect(session, &QObject::destroyed, this, [this]() { --m_active; });
        emit incomingSession(session);
    }
}

} // namespace rc::share
