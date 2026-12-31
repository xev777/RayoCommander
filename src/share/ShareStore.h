// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QSettings>
#include <QString>
#include <QVector>

namespace rc::share {

struct TrustedPeer {
    QString id;
    QString name;
    QByteArray secret; // the long-term secret derived when the two devices were paired
};

/// This device's identity for "Enviar a otro equipo", its trusted (paired) devices and the receive options.
/// Backed by QSettings -- by default the same place as the rest of the app, or an .ini file for tests.
class ShareStore {
public:
    ShareStore() = default;
    explicit ShareStore(const QString& iniPath) : m_settings(iniPath, QSettings::IniFormat) {}

    /// Stable random id of this installation (created on first use).
    QString deviceId() const;
    /// Name other devices see; defaults to the computer's host name.
    QString deviceName() const;
    void setDeviceName(const QString& name);

    /// Receiving is OFF by default: nothing listens on the network until the user turns it on.
    bool receiveEnabled() const;
    void setReceiveEnabled(bool enabled);
    /// Folder where received files go; defaults to "RayoCommander" inside the user's Downloads folder.
    QString receiveDirectory() const;
    void setReceiveDirectory(const QString& dir);

    QVector<TrustedPeer> trustedPeers() const;
    bool findPeer(const QString& id, TrustedPeer* out = nullptr) const;
    void addOrUpdatePeer(const TrustedPeer& peer);
    void removePeer(const QString& id);

private:
    mutable QSettings m_settings{ QStringLiteral("RayoCommander"), QStringLiteral("RayoCommander") };
};

} // namespace rc::share
