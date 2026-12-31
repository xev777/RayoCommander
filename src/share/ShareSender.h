// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "share/ShareChannel.h"
#include "share/ShareStore.h"
#include "share/ShareTransfer.h"

#include <QFile>
#include <QHostAddress>
#include <QObject>
#include <QTimer>

namespace rc::share {

/// Sends files to one other device: connects, authenticates (pairing first if the device is new),
/// offers the files, waits for the other user's decision and streams them. One object per transfer.
class ShareSender : public QObject {
    Q_OBJECT
public:
    /// `store` must outlive the sender.
    explicit ShareSender(ShareStore* store, QObject* parent = nullptr);

    /// `peerId` is the id the device announced when it was discovered; it must match the one that answers.
    void start(const QHostAddress& host, quint16 port, const QString& peerId, const QString& peerName,
               const QStringList& paths);
    /// Answer to codeRequested(): the pairing code shown on the other device.
    void provideCode(const QString& code);
    void cancel();

signals:
    /// The device is not paired yet: ask the user for the code now showing on its screen.
    void codeRequested(const QString& peerName);
    void awaitingAcceptance(const QString& peerName);
    void progress(qint64 bytesDone, qint64 bytesTotal, const QString& currentFile);
    void finished(bool ok, const QString& message);

private:
    enum class State { Connecting, WaitHelloReply, WaitCode, WaitProof, WaitDecision, Sending, WaitDone, Finished };

    void onConnected();
    void onFrame(FrameType type, const QByteArray& payload);
    void onHelloReply(const QByteArray& payload);
    void onProof();
    void startSending();
    void pump();
    bool openCurrent();
    void fail(const QString& message);
    void succeed();
    void armTimeout(int ms);

    ShareStore* m_store;
    SecureChannel* m_channel = nullptr;
    State m_state = State::Connecting;
    QTimer m_timeout;

    QHostAddress m_host;
    quint16 m_port = 0;
    QString m_peerId;
    QString m_peerName;
    bool m_pairing = false;
    QByteArray m_clientNonce;
    QByteArray m_serverNonce;
    QByteArray m_secret;
    QVector<ShareFile> m_files;
    qint64 m_totalBytes = 0;

    int m_index = -1;
    QFile m_file;
    qint64 m_fileSent = 0;
    qint64 m_bytesDone = 0;
    bool m_pumping = false;
};

} // namespace rc::share
