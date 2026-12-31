// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "share/ShareStore.h"
#include "share/ShareTransfer.h"

#include <QDateTime>
#include <QHostAddress>
#include <QMap>
#include <QObject>
#include <QTimer>
#include <QUdpSocket>

namespace rc::share {

/// A RayoCommander seen on the local network that is currently willing to receive files.
struct DiscoveredPeer {
    QString id;
    QString name;
    QHostAddress address;
    quint16 port = 0;
    QDateTime lastSeen;
    bool paired = false; // already in this device's trusted list
};

/// Finds other devices on the same network: while receiving is on, a small UDP beacon (this device's
/// id, name and TCP port -- nothing else) goes out every few seconds, and beacons from others are
/// collected into a list that expires entries that stop being heard.
class ShareDiscovery : public QObject {
    Q_OBJECT
public:
    explicit ShareDiscovery(ShareStore* store, QObject* parent = nullptr);

    /// `receivePort` != 0 announces this device (receiving is on); 0 only listens, so the "Send to"
    /// list works even while this device is not receiving. `udpPort` is overridable for tests.
    bool start(quint16 receivePort, quint16 udpPort = kDiscoveryPort);
    void stop();
    void setReceivePort(quint16 port) { m_receivePort = port; }

    /// Extra unicast target besides the broadcast addresses (used by tests, and to reach a device whose
    /// network blocks broadcasts). `port` 0 means the discovery port in use.
    void addExtraTarget(const QHostAddress& address, quint16 port = 0) { m_extraTargets.push_back({ address, port }); }

    QList<DiscoveredPeer> peers() const;

    /// Sends one beacon right now (also what the timer does).
    void announceNow();

signals:
    void peersChanged();

private:
    void onReadyRead();
    void prune();

    ShareStore* m_store;
    QUdpSocket m_socket;
    QTimer m_beaconTimer;
    QTimer m_pruneTimer;
    quint16 m_receivePort = 0;
    quint16 m_udpPort = kDiscoveryPort;
    QList<QPair<QHostAddress, quint16>> m_extraTargets;
    QMap<QString, DiscoveredPeer> m_peers;
};

} // namespace rc::share
