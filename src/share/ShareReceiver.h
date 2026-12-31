// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "share/ShareChannel.h"
#include "share/ShareStore.h"
#include "share/ShareTransfer.h"

#include <QFile>
#include <QObject>
#include <QTcpServer>
#include <QTimer>

namespace rc::share {

class ShareReceiver;

/// One incoming connection: handshake (trusted or pairing), the offer, the user's decision, the files.
/// The UI listens to its signals; nothing is written to disk before accept() is called.
class ReceiverSession : public QObject {
    Q_OBJECT
public:
    ReceiverSession(ShareStore* store, QTcpSocket* socket, QObject* parent = nullptr);

    QString peerName() const { return m_peerName; }
    QVector<ShareFile> files() const { return m_files; }
    qint64 totalBytes() const { return m_totalBytes; }

    /// The user agreed: receive the offered files into `destDir` (created if missing).
    void accept(const QString& destDir);
    /// The user refused (or closed the prompt).
    void reject(const QString& reason = QString());
    void cancel();

signals:
    /// A device that is not paired yet wants to pair: show this one-time `code` so it can be typed there.
    void pairingCode(const QString& peerName, const QString& code);
    void pairingFinished(bool ok, const QString& peerName);
    /// A paired device offers `files`: ask the user, then call accept() or reject().
    void offerReceived(const QString& peerName, const QVector<rc::share::ShareFile>& files, qint64 totalBytes);
    void progress(qint64 bytesDone, qint64 bytesTotal, const QString& currentFile);
    void finished(bool ok, const QString& message, const QStringList& savedPaths);

private:
    enum class State { WaitHello, WaitProof, WaitOffer, WaitDecision, Receiving, Finished };

    void onFrame(FrameType type, const QByteArray& payload);
    void onHello(const QByteArray& payload);
    void onProof();
    void onOffer(const QByteArray& payload);
    void onFileStart(const QByteArray& payload);
    void onFileData(const QByteArray& payload);
    void onFileEnd();
    void onDone();
    void fail(const QString& message, bool tellPeer = true);
    void finishWith(bool ok, const QString& message);
    void armTimeout(int ms);

    ShareStore* m_store;
    SecureChannel* m_channel;
    State m_state = State::WaitHello;
    QTimer m_timeout;

    QString m_peerId;
    QString m_peerName;
    bool m_pairing = false;
    QString m_code; // only while pairing
    QByteArray m_pairSecret; // what to store once the peer proves it knows the code

    QVector<ShareFile> m_files;
    qint64 m_totalBytes = 0;
    QString m_destDir;
    QStringList m_saved;

    int m_currentIndex = -1;
    QFile m_currentFile;
    qint64 m_currentReceived = 0;
    qint64 m_bytesDone = 0;
};

/// Listens for other RayoCommander instances that want to send files. Only active while the user has
/// receiving turned on; every connection becomes a ReceiverSession.
class ShareReceiver : public QObject {
    Q_OBJECT
public:
    explicit ShareReceiver(ShareStore* store, QObject* parent = nullptr);

    /// Starts listening on an arbitrary free port; false if the port could not be opened.
    bool start();
    void stop();
    bool isListening() const { return m_server.isListening(); }
    quint16 port() const { return m_server.serverPort(); }

signals:
    void incomingSession(rc::share::ReceiverSession* session);

private:
    void onNewConnection();

    ShareStore* m_store;
    QTcpServer m_server;
    int m_active = 0;
};

} // namespace rc::share
