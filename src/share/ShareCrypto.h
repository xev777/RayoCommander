// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QString>

namespace rc::share {

/// Small cryptographic helpers for "Enviar a otro equipo". Qt has no cipher, so this first version
/// only *authenticates* (HMAC-SHA256, from QMessageAuthenticationCode): nobody can alter or inject
/// files, but the content is not encrypted on the wire. The helpers are kept apart so a TLS or AEAD
/// layer can replace them later without touching the protocol logic.

/// `count` bytes from the operating system's secure random generator.
QByteArray randomBytes(int count);

QByteArray hmacSha256(const QByteArray& key, const QByteArray& data);

/// Compares two byte arrays in time that does not depend on where they first differ.
bool constantTimeEqual(const QByteArray& a, const QByteArray& b);

/// A fresh one-time pairing code, "ABCD-EFGH" (8 symbols, no look-alike characters, ~39 bits).
QString generatePairingCode();

/// Upper-cases and drops spaces and dashes, so "abcd efgh" and "ABCD-EFGH" are the same code.
QString normalizePairingCode(const QString& code);

/// The secret both sides derive from a pairing code and the two handshake nonces. It is stored as the
/// long-term secret of the pair, so later transfers need no code.
QByteArray pairingSecret(const QString& code, const QByteArray& clientNonce, const QByteArray& serverNonce,
                         const QString& clientId, const QString& serverId);

/// The per-connection key used to authenticate every frame, from the pair's secret and fresh nonces.
QByteArray sessionKey(const QByteArray& secret, const QByteArray& clientNonce, const QByteArray& serverNonce,
                      const QString& clientId, const QString& serverId);

} // namespace rc::share
