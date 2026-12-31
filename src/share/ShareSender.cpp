// SPDX-License-Identifier: GPL-3.0-or-later
#include "share/ShareSender.h"
#include "share/ShareCrypto.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTcpSocket>

namespace rc::share {

namespace {
constexpr int kConnectTimeoutMs = 10 * 1000;
constexpr int kCodeTimeoutMs = 120 * 1000;
constexpr int kDecisionTimeoutMs = 190 * 1000; // a little longer than the receiver's own wait
constexpr int kStallTimeoutMs = 30 * 1000;
constexpr qint64 kHighWater = 2 * 1024 * 1024; // do not queue more than this in the socket

QByteArray json(const QJsonObject& object) {
    return QJsonDocument(object).toJson(QJsonDocument::Compact);
}
} // namespace

ShareSender::ShareSender(ShareStore* store, QObject* parent) : QObject(parent), m_store(store) {
    m_timeout.setSingleShot(true);
    connect(&m_timeout, &QTimer::timeout, this, [this]() { fail(tr("Tiempo de espera agotado.")); });
}

void ShareSender::armTimeout(int ms) {
    m_timeout.start(ms);
}

void ShareSender::start(const QHostAddress& host, quint16 port, const QString& peerId, const QString& peerName,
                        const QStringList& paths) {
    m_host = host;
    m_port = port;
    m_peerId = peerId;
    m_peerName = peerName;

    QString error;
    m_files = expandPaths(paths, &error);
    if (m_files.isEmpty()) {
        QMetaObject::invokeMethod(this, [this, error]() { fail(error); }, Qt::QueuedConnection);
        return;
    }
    m_totalBytes = 0;
    for (const ShareFile& file : m_files)
        m_totalBytes += file.size;

    TrustedPeer peer;
    m_pairing = !m_store->findPeer(peerId, &peer);
    if (!m_pairing)
        m_secret = peer.secret;

    auto* socket = new QTcpSocket;
    m_channel = new SecureChannel(socket, this);
    connect(m_channel, &SecureChannel::frame, this, &ShareSender::onFrame);
    connect(m_channel, &SecureChannel::protocolError, this, [this](const QString& reason) { fail(reason); });
    connect(m_channel, &SecureChannel::drained, this, &ShareSender::pump);
    connect(m_channel, &SecureChannel::closed, this, [this]() {
        if (m_state != State::Finished)
            fail(tr("El otro equipo cerró la conexión."));
    });
    connect(socket, &QTcpSocket::connected, this, &ShareSender::onConnected);
    connect(socket, &QTcpSocket::errorOccurred, this, [this](QAbstractSocket::SocketError) {
        if (m_state == State::Connecting)
            fail(tr("No se pudo conectar con «%1».").arg(m_peerName));
    });
    armTimeout(kConnectTimeoutMs);
    socket->connectToHost(host, port);
}

void ShareSender::onConnected() {
    m_clientNonce = randomBytes(16);
    m_channel->send(FrameType::Hello,
                    json({ { QStringLiteral("mode"), m_pairing ? QStringLiteral("pair") : QStringLiteral("auth") },
                           { QStringLiteral("id"), m_store->deviceId() },
                           { QStringLiteral("name"), m_store->deviceName() },
                           { QStringLiteral("nonce"), QString::fromLatin1(m_clientNonce.toHex()) } }));
    m_state = State::WaitHelloReply;
    armTimeout(kStallTimeoutMs);
}

void ShareSender::onFrame(FrameType type, const QByteArray& payload) {
    switch (m_state) {
    case State::WaitHelloReply:
        if (type == FrameType::HelloReply)
            onHelloReply(payload);
        else
            fail(tr("Respuesta no válida del otro equipo."));
        break;
    case State::WaitProof:
        if (type == FrameType::Proof)
            onProof();
        else if (type == FrameType::Error)
            fail(QString::fromUtf8(payload));
        else
            fail(tr("Respuesta no válida del otro equipo."));
        break;
    case State::WaitDecision:
        if (type == FrameType::Accept)
            startSending();
        else if (type == FrameType::Reject) {
            const QString reason = QString::fromUtf8(payload);
            fail(reason.isEmpty() ? tr("«%1» rechazó los archivos.").arg(m_peerName) : reason);
        } else {
            fail(tr("Respuesta no válida del otro equipo."));
        }
        break;
    case State::WaitDone:
        if (type == FrameType::Done)
            succeed();
        else if (type == FrameType::Error)
            fail(QString::fromUtf8(payload));
        else
            fail(tr("Respuesta no válida del otro equipo."));
        break;
    case State::Sending:
        if (type == FrameType::Error)
            fail(QString::fromUtf8(payload));
        break;
    default:
        break;
    }
}

void ShareSender::onHelloReply(const QByteArray& payload) {
    const QJsonObject reply = QJsonDocument::fromJson(payload).object();
    const QString status = reply.value(QStringLiteral("status")).toString();
    if (reply.value(QStringLiteral("id")).toString() != m_peerId && status != QLatin1String("unknown")) {
        fail(tr("El equipo que respondió no es el que elegiste."));
        return;
    }
    if (status == QLatin1String("unknown")) {
        m_store->removePeer(m_peerId);
        fail(tr("«%1» ya no te tiene emparejado. Vuelve a enviar para emparejar de nuevo.").arg(m_peerName));
        return;
    }
    m_serverNonce = QByteArray::fromHex(reply.value(QStringLiteral("nonce")).toString().toLatin1());
    if (m_serverNonce.size() != 16 || (status != QLatin1String("ok") && status != QLatin1String("pair"))) {
        fail(tr("Respuesta no válida del otro equipo."));
        return;
    }
    if (m_pairing != (status == QLatin1String("pair"))) {
        fail(tr("El otro equipo no coincide en el modo de emparejamiento."));
        return;
    }

    if (m_pairing) {
        m_state = State::WaitCode;
        armTimeout(kCodeTimeoutMs);
        emit codeRequested(m_peerName);
        return;
    }
    m_channel->setKey(sessionKey(m_secret, m_clientNonce, m_serverNonce, m_store->deviceId(), m_peerId));
    m_channel->send(FrameType::Proof);
    m_state = State::WaitProof;
    armTimeout(kStallTimeoutMs);
}

void ShareSender::provideCode(const QString& code) {
    if (m_state != State::WaitCode)
        return;
    m_secret = pairingSecret(code, m_clientNonce, m_serverNonce, m_store->deviceId(), m_peerId);
    m_channel->setKey(sessionKey(m_secret, m_clientNonce, m_serverNonce, m_store->deviceId(), m_peerId));
    m_channel->send(FrameType::Proof);
    m_state = State::WaitProof;
    armTimeout(kStallTimeoutMs);
}

void ShareSender::onProof() {
    // The receiver's keyed Proof verified, so it knows the secret too: it is the device we meant to reach.
    if (m_pairing)
        m_store->addOrUpdatePeer({ m_peerId, m_peerName, m_secret });
    m_channel->send(FrameType::Offer, encodeOffer(m_files));
    m_state = State::WaitDecision;
    armTimeout(kDecisionTimeoutMs);
    emit awaitingAcceptance(m_peerName);
}

void ShareSender::startSending() {
    m_state = State::Sending;
    m_index = -1;
    m_bytesDone = 0;
    armTimeout(kStallTimeoutMs);
    pump();
}

bool ShareSender::openCurrent() {
    m_file.setFileName(m_files.at(m_index).absPath);
    if (!m_file.open(QIODevice::ReadOnly)) {
        fail(tr("No se pudo leer «%1».").arg(QDir::toNativeSeparators(m_files.at(m_index).absPath)));
        return false;
    }
    m_fileSent = 0;
    m_channel->send(FrameType::FileStart, json({ { QStringLiteral("i"), m_index } }));
    return true;
}

void ShareSender::pump() {
    if (m_state != State::Sending || m_pumping)
        return;
    m_pumping = true;
    while (m_state == State::Sending && m_channel->pendingBytes() < kHighWater) {
        if (!m_file.isOpen()) {
            if (++m_index >= m_files.size()) {
                m_channel->send(FrameType::Done);
                m_state = State::WaitDone;
                armTimeout(kDecisionTimeoutMs);
                break;
            }
            if (!openCurrent())
                break;
        }
        const QByteArray chunk = m_file.read(kChunkSize);
        if (chunk.isEmpty()) {
            if (m_file.error() != QFileDevice::NoError || m_fileSent != m_files.at(m_index).size) {
                fail(tr("«%1» cambió mientras se enviaba.").arg(m_files.at(m_index).relPath));
                break;
            }
            m_file.close();
            m_channel->send(FrameType::FileEnd);
            continue;
        }
        m_fileSent += chunk.size();
        if (m_fileSent > m_files.at(m_index).size) {
            fail(tr("«%1» cambió mientras se enviaba.").arg(m_files.at(m_index).relPath));
            break;
        }
        m_channel->send(FrameType::FileData, chunk);
        m_bytesDone += chunk.size();
        emit progress(m_bytesDone, m_totalBytes, m_files.at(m_index).relPath);
        armTimeout(kStallTimeoutMs);
    }
    m_pumping = false;
}

void ShareSender::cancel() {
    fail(tr("Envío cancelado."));
}

void ShareSender::fail(const QString& message) {
    if (m_state == State::Finished)
        return;
    m_state = State::Finished;
    m_timeout.stop();
    if (m_file.isOpen())
        m_file.close();
    if (m_channel)
        m_channel->close();
    emit finished(false, message);
}

void ShareSender::succeed() {
    if (m_state == State::Finished)
        return;
    m_state = State::Finished;
    m_timeout.stop();
    if (m_channel)
        m_channel->close();
    emit finished(true, tr("Enviados %1 archivos a «%2».").arg(m_files.size()).arg(m_peerName));
}

} // namespace rc::share
