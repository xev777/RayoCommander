// SPDX-License-Identifier: GPL-3.0-or-later
#include "share/ShareChannel.h"
#include "share/ShareCrypto.h"

#include <QtEndian>

namespace rc::share {

namespace {
constexpr int kTagSize = 32; // HMAC-SHA256

QByteArray tagFor(const QByteArray& key, quint64 seq, FrameType type, const QByteArray& payload) {
    QByteArray data;
    data.reserve(9 + payload.size());
    quint64 be = qToBigEndian(seq);
    data.append(reinterpret_cast<const char*>(&be), sizeof(be));
    data.append(static_cast<char>(type));
    data.append(payload);
    return hmacSha256(key, data);
}
} // namespace

SecureChannel::SecureChannel(QTcpSocket* socket, QObject* parent) : QObject(parent), m_socket(socket) {
    m_socket->setParent(this);
    connect(m_socket, &QTcpSocket::readyRead, this, &SecureChannel::onReadyRead);
    connect(m_socket, &QTcpSocket::disconnected, this, [this]() { emit closed(); });
    connect(m_socket, &QTcpSocket::bytesWritten, this, [this]() {
        if (m_socket && m_socket->bytesToWrite() == 0)
            emit drained();
    });
}

void SecureChannel::setKey(const QByteArray& key) {
    m_key = key;
    m_sendSeq = 0;
    m_recvSeq = 0;
}

qint64 SecureChannel::pendingBytes() const {
    return m_socket ? m_socket->bytesToWrite() : 0;
}

void SecureChannel::close() {
    if (m_socket)
        m_socket->disconnectFromHost();
}

void SecureChannel::send(FrameType type, const QByteArray& payload) {
    if (!m_socket || m_failed)
        return;
    QByteArray tag;
    if (isKeyed())
        tag = tagFor(m_key, m_sendSeq++, type, payload);
    QByteArray out;
    out.reserve(5 + payload.size() + tag.size());
    const quint32 length = qToBigEndian(static_cast<quint32>(1 + payload.size() + tag.size()));
    out.append(reinterpret_cast<const char*>(&length), sizeof(length));
    out.append(static_cast<char>(type));
    out.append(payload);
    out.append(tag);
    m_socket->write(out);
}

void SecureChannel::onReadyRead() {
    if (!m_socket || m_failed)
        return;
    m_buffer.append(m_socket->readAll());
    parse();
}

void SecureChannel::parse() {
    // One frame at a time: a handler may call setKey() and the next frame must then be verified with it.
    while (!m_failed) {
        if (m_buffer.size() < 4)
            return;
        const quint32 length = qFromBigEndian<quint32>(reinterpret_cast<const uchar*>(m_buffer.constData()));
        if (length < 1 || length > kMaxFrameBody + kTagSize + 1) {
            m_failed = true;
            emit protocolError(tr("Trama de tamaño no válido"));
            close();
            return;
        }
        if (m_buffer.size() < 4 + static_cast<qsizetype>(length))
            return;

        const auto type = static_cast<FrameType>(static_cast<quint8>(m_buffer.at(4)));
        QByteArray payload;
        if (isKeyed()) {
            if (length < 1 + kTagSize) {
                m_failed = true;
                emit protocolError(tr("Trama sin firma"));
                close();
                return;
            }
            payload = m_buffer.mid(5, length - 1 - kTagSize);
            const QByteArray tag = m_buffer.mid(5 + payload.size(), kTagSize);
            if (!constantTimeEqual(tag, tagFor(m_key, m_recvSeq, type, payload))) {
                m_failed = true;
                emit protocolError(tr("Firma de trama incorrecta"));
                close();
                return;
            }
            ++m_recvSeq;
        } else {
            payload = m_buffer.mid(5, length - 1);
        }
        m_buffer.remove(0, 4 + length);
        QPointer<SecureChannel> self(this); // a handler may delete the channel
        emit frame(type, payload);
        if (!self)
            return;
    }
}

} // namespace rc::share
