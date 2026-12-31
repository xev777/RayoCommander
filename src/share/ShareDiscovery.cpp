// SPDX-License-Identifier: GPL-3.0-or-later
#include "share/ShareDiscovery.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkDatagram>
#include <QNetworkInterface>

namespace rc::share {

namespace {
constexpr int kBeaconIntervalMs = 3000;
constexpr int kExpireAfterMs = 10000;
constexpr int kMaxDatagram = 512;
} // namespace

ShareDiscovery::ShareDiscovery(ShareStore* store, QObject* parent) : QObject(parent), m_store(store) {
    connect(&m_socket, &QUdpSocket::readyRead, this, &ShareDiscovery::onReadyRead);
    connect(&m_beaconTimer, &QTimer::timeout, this, &ShareDiscovery::announceNow);
    connect(&m_pruneTimer, &QTimer::timeout, this, &ShareDiscovery::prune);
}

bool ShareDiscovery::start(quint16 receivePort, quint16 udpPort) {
    stop();
    m_receivePort = receivePort;
    m_udpPort = udpPort;
    // ShareAddress so several instances (and the tests) can listen on the same port of one machine.
    if (!m_socket.bind(QHostAddress::AnyIPv4, udpPort, QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint))
        return false;
    m_beaconTimer.start(kBeaconIntervalMs);
    m_pruneTimer.start(1000);
    announceNow();
    return true;
}

void ShareDiscovery::stop() {
    m_beaconTimer.stop();
    m_pruneTimer.stop();
    m_socket.close();
    if (!m_peers.isEmpty()) {
        m_peers.clear();
        emit peersChanged();
    }
}

void ShareDiscovery::announceNow() {
    if (m_receivePort == 0 || m_socket.state() != QAbstractSocket::BoundState)
        return;
    const QByteArray beacon = QJsonDocument(QJsonObject{ { QStringLiteral("app"), QStringLiteral("RayoCommander") },
                                                          { QStringLiteral("v"), 1 },
                                                          { QStringLiteral("id"), m_store->deviceId() },
                                                          { QStringLiteral("name"), m_store->deviceName() },
                                                          { QStringLiteral("port"), int(m_receivePort) } })
                                  .toJson(QJsonDocument::Compact);

    QList<QPair<QHostAddress, quint16>> targets = m_extraTargets;
    targets.push_back({ QHostAddress::Broadcast, 0 });
    for (const QNetworkInterface& iface : QNetworkInterface::allInterfaces()) {
        if (!(iface.flags() & QNetworkInterface::IsUp) || !(iface.flags() & QNetworkInterface::IsRunning) ||
            (iface.flags() & QNetworkInterface::IsLoopBack))
            continue;
        for (const QNetworkAddressEntry& entry : iface.addressEntries()) {
            if (entry.ip().protocol() == QAbstractSocket::IPv4Protocol && !entry.broadcast().isNull())
                targets.push_back({ entry.broadcast(), 0 });
        }
    }
    for (const auto& target : targets)
        m_socket.writeDatagram(beacon, target.first, target.second ? target.second : m_udpPort);
}

void ShareDiscovery::onReadyRead() {
    bool changed = false;
    while (m_socket.hasPendingDatagrams()) {
        const QNetworkDatagram datagram = m_socket.receiveDatagram(kMaxDatagram);
        if (datagram.data().size() >= kMaxDatagram)
            continue; // oversized: not one of ours
        const QJsonObject obj = QJsonDocument::fromJson(datagram.data()).object();
        if (obj.value(QStringLiteral("app")).toString() != QLatin1String("RayoCommander"))
            continue;
        const QString id = obj.value(QStringLiteral("id")).toString();
        const int port = obj.value(QStringLiteral("port")).toInt();
        if (id.isEmpty() || id.size() > 64 || port <= 0 || port > 65535 || id == m_store->deviceId())
            continue;

        QHostAddress address = datagram.senderAddress();
        if (address.protocol() == QAbstractSocket::IPv6Protocol) {
            bool ok = false;
            const QHostAddress v4(address.toIPv4Address(&ok));
            if (ok)
                address = v4;
        }
        DiscoveredPeer peer;
        peer.id = id;
        peer.name = obj.value(QStringLiteral("name")).toString().left(60);
        peer.address = address;
        peer.port = static_cast<quint16>(port);
        peer.lastSeen = QDateTime::currentDateTimeUtc();
        peer.paired = m_store->findPeer(id);

        const auto it = m_peers.constFind(id);
        if (it == m_peers.constEnd() || it->address != peer.address || it->port != peer.port || it->name != peer.name ||
            it->paired != peer.paired)
            changed = true;
        m_peers.insert(id, peer);
    }
    if (changed)
        emit peersChanged();
}

void ShareDiscovery::prune() {
    const QDateTime limit = QDateTime::currentDateTimeUtc().addMSecs(-kExpireAfterMs);
    bool changed = false;
    for (auto it = m_peers.begin(); it != m_peers.end();) {
        if (it->lastSeen < limit) {
            it = m_peers.erase(it);
            changed = true;
        } else {
            ++it;
        }
    }
    if (changed)
        emit peersChanged();
}

QList<DiscoveredPeer> ShareDiscovery::peers() const {
    return m_peers.values();
}

} // namespace rc::share
