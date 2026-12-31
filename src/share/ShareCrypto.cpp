// SPDX-License-Identifier: GPL-3.0-or-later
#include "share/ShareCrypto.h"

#include <QCryptographicHash>
#include <QMessageAuthenticationCode>
#include <QRandomGenerator>

namespace rc::share {

namespace {
// No 0/O, 1/I/L: a code read aloud or typed from a screen must not be ambiguous.
constexpr char kAlphabet[] = "23456789ABCDEFGHJKMNPQRSTUVWXYZ";
constexpr int kAlphabetSize = sizeof(kAlphabet) - 1;
constexpr int kCodeLength = 8;

QByteArray joinParts(const QByteArray& label, const QByteArray& clientNonce, const QByteArray& serverNonce,
                     const QString& clientId, const QString& serverId) {
    return label + '|' + clientNonce.toHex() + '|' + serverNonce.toHex() + '|' + clientId.toUtf8() + '|' +
           serverId.toUtf8();
}
} // namespace

QByteArray randomBytes(int count) {
    QByteArray out(count, Qt::Uninitialized);
    QRandomGenerator* rng = QRandomGenerator::system();
    for (int i = 0; i < count; ++i)
        out[i] = static_cast<char>(rng->bounded(256));
    return out;
}

QByteArray hmacSha256(const QByteArray& key, const QByteArray& data) {
    return QMessageAuthenticationCode::hash(data, key, QCryptographicHash::Sha256);
}

bool constantTimeEqual(const QByteArray& a, const QByteArray& b) {
    if (a.size() != b.size())
        return false;
    unsigned char diff = 0;
    for (int i = 0; i < a.size(); ++i)
        diff |= static_cast<unsigned char>(a[i]) ^ static_cast<unsigned char>(b[i]);
    return diff == 0;
}

QString generatePairingCode() {
    QString code;
    QRandomGenerator* rng = QRandomGenerator::system();
    for (int i = 0; i < kCodeLength; ++i) {
        if (i == kCodeLength / 2)
            code += QLatin1Char('-');
        code += QLatin1Char(kAlphabet[rng->bounded(kAlphabetSize)]);
    }
    return code;
}

QString normalizePairingCode(const QString& code) {
    QString out;
    for (const QChar c : code.toUpper()) {
        if (c != QLatin1Char('-') && !c.isSpace())
            out += c;
    }
    return out;
}

QByteArray pairingSecret(const QString& code, const QByteArray& clientNonce, const QByteArray& serverNonce,
                         const QString& clientId, const QString& serverId) {
    const QByteArray codeKey = QCryptographicHash::hash(normalizePairingCode(code).toUtf8(), QCryptographicHash::Sha256);
    return hmacSha256(codeKey, joinParts("rc-share-pair", clientNonce, serverNonce, clientId, serverId));
}

QByteArray sessionKey(const QByteArray& secret, const QByteArray& clientNonce, const QByteArray& serverNonce,
                      const QString& clientId, const QString& serverId) {
    return hmacSha256(secret, joinParts("rc-share-session", clientNonce, serverNonce, clientId, serverId));
}

} // namespace rc::share
