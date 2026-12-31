// SPDX-License-Identifier: GPL-3.0-or-later
#include "share/ShareStore.h"
#include "share/ShareCrypto.h"

#include <algorithm>

#include <QHostInfo>
#include <QStandardPaths>
#include <QUuid>

namespace rc::share {

QString ShareStore::deviceId() const {
    QString id = m_settings.value(QStringLiteral("share/deviceId")).toString();
    if (id.isEmpty()) {
        id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        m_settings.setValue(QStringLiteral("share/deviceId"), id);
    }
    return id;
}

QString ShareStore::deviceName() const {
    const QString name = m_settings.value(QStringLiteral("share/deviceName")).toString().trimmed();
    return name.isEmpty() ? QHostInfo::localHostName() : name;
}

void ShareStore::setDeviceName(const QString& name) {
    m_settings.setValue(QStringLiteral("share/deviceName"), name.trimmed().left(60));
}

bool ShareStore::receiveEnabled() const {
    return m_settings.value(QStringLiteral("share/receiveEnabled"), false).toBool();
}

void ShareStore::setReceiveEnabled(bool enabled) {
    m_settings.setValue(QStringLiteral("share/receiveEnabled"), enabled);
}

QString ShareStore::receiveDirectory() const {
    const QString stored = m_settings.value(QStringLiteral("share/receiveDir")).toString();
    if (!stored.isEmpty())
        return stored;
    QString downloads = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    if (downloads.isEmpty())
        downloads = QStandardPaths::writableLocation(QStandardPaths::HomeLocation);
    return downloads + QStringLiteral("/RayoCommander");
}

void ShareStore::setReceiveDirectory(const QString& dir) {
    m_settings.setValue(QStringLiteral("share/receiveDir"), dir);
}

QVector<TrustedPeer> ShareStore::trustedPeers() const {
    QVector<TrustedPeer> peers;
    const int count = m_settings.beginReadArray(QStringLiteral("share/peers"));
    for (int i = 0; i < count; ++i) {
        m_settings.setArrayIndex(i);
        TrustedPeer peer;
        peer.id = m_settings.value(QStringLiteral("id")).toString();
        peer.name = m_settings.value(QStringLiteral("name")).toString();
        peer.secret = QByteArray::fromHex(m_settings.value(QStringLiteral("secret")).toByteArray());
        if (!peer.id.isEmpty() && !peer.secret.isEmpty())
            peers.push_back(peer);
    }
    m_settings.endArray();
    return peers;
}

bool ShareStore::findPeer(const QString& id, TrustedPeer* out) const {
    for (const TrustedPeer& peer : trustedPeers()) {
        if (peer.id == id) {
            if (out)
                *out = peer;
            return true;
        }
    }
    return false;
}

void ShareStore::addOrUpdatePeer(const TrustedPeer& peer) {
    QVector<TrustedPeer> peers = trustedPeers();
    bool replaced = false;
    for (TrustedPeer& existing : peers) {
        if (existing.id == peer.id) {
            existing = peer;
            replaced = true;
        }
    }
    if (!replaced)
        peers.push_back(peer);

    m_settings.remove(QStringLiteral("share/peers"));
    m_settings.beginWriteArray(QStringLiteral("share/peers"), peers.size());
    for (int i = 0; i < peers.size(); ++i) {
        m_settings.setArrayIndex(i);
        m_settings.setValue(QStringLiteral("id"), peers[i].id);
        m_settings.setValue(QStringLiteral("name"), peers[i].name);
        m_settings.setValue(QStringLiteral("secret"), peers[i].secret.toHex());
    }
    m_settings.endArray();
}

void ShareStore::removePeer(const QString& id) {
    QVector<TrustedPeer> peers = trustedPeers();
    peers.erase(std::remove_if(peers.begin(), peers.end(), [&](const TrustedPeer& p) { return p.id == id; }),
                peers.end());
    m_settings.remove(QStringLiteral("share/peers"));
    m_settings.beginWriteArray(QStringLiteral("share/peers"), peers.size());
    for (int i = 0; i < peers.size(); ++i) {
        m_settings.setArrayIndex(i);
        m_settings.setValue(QStringLiteral("id"), peers[i].id);
        m_settings.setValue(QStringLiteral("name"), peers[i].name);
        m_settings.setValue(QStringLiteral("secret"), peers[i].secret.toHex());
    }
    m_settings.endArray();
}

} // namespace rc::share
