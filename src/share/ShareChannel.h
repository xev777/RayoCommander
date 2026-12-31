// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QTcpSocket>

namespace rc::share {

/// Kinds of frame of the transfer protocol (see ShareSender / ShareReceiver for the conversation).
enum class FrameType : quint8 {
    Hello = 1,      // client -> server, before any key exists
    HelloReply = 2, // server -> client, before any key exists
    Proof = 3,      // first keyed frame in each direction: proves the sender knows the secret
    Offer = 4,      // the list of files about to be sent
    Accept = 5,
    Reject = 6,
    FileStart = 7,
    FileData = 8,
    FileEnd = 9,
    Done = 10,
    Error = 11,
};

/// Largest frame body accepted (a 20,000-file offer fits comfortably; file data uses 256 KiB frames).
constexpr qint64 kMaxFrameBody = 8 * 1024 * 1024;

/// Length-prefixed frames over a TCP socket. Once a key is set every frame carries an HMAC-SHA256 tag over
/// (direction sequence number, type, payload): a forged, altered, replayed, dropped or reordered frame is
/// detected and the connection is closed.
///
/// Wire format: [u32 big-endian length of what follows][u8 type][payload][32-byte tag, only when keyed].
class SecureChannel : public QObject {
    Q_OBJECT
public:
    /// Adopts `socket` (it is re-parented to the channel).
    explicit SecureChannel(QTcpSocket* socket, QObject* parent = nullptr);

    /// From now on frames in both directions are tagged and verified; sequence numbers restart at 0.
    void setKey(const QByteArray& key);
    bool isKeyed() const { return !m_key.isEmpty(); }

    void send(FrameType type, const QByteArray& payload = QByteArray());

    QTcpSocket* socket() const { return m_socket; }
    /// Bytes queued in the socket and not yet written -- senders wait for this to drain (back-pressure).
    qint64 pendingBytes() const;
    void close();

signals:
    void frame(rc::share::FrameType type, const QByteArray& payload);
    /// A malformed or unauthentic frame arrived; the channel has already been closed.
    void protocolError(const QString& reason);
    void closed();
    void drained(); // the socket wrote everything queued so far

private:
    void onReadyRead();
    void parse();

    QPointer<QTcpSocket> m_socket;
    QByteArray m_buffer;
    QByteArray m_key;
    quint64 m_sendSeq = 0;
    quint64 m_recvSeq = 0;
    bool m_failed = false;
};

} // namespace rc::share

Q_DECLARE_METATYPE(rc::share::FrameType)
