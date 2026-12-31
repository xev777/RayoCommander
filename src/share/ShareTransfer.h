// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>
#include <QVector>

namespace rc::share {

/// One file of a transfer: where it is on the sender, and the relative path it will have on the receiver.
struct ShareFile {
    QString relPath;  // "folder/sub/file.txt", forward slashes
    qint64 size = 0;
    QString absPath;  // only meaningful on the sender
};

constexpr int kChunkSize = 256 * 1024;
constexpr int kMaxFilesPerOffer = 20000;
constexpr quint16 kDiscoveryPort = 47021;

/// True when `relPath` is a clean relative path that is safe to create under the receive folder: no "..",
/// no absolute or drive prefixes, no backslashes or ':' , no control characters, no empty components and
/// no names Windows treats as devices (CON, NUL, COM1...) or silently renames (trailing dot or space).
bool isSafeRelativePath(const QString& relPath);

/// Turns the files and folders chosen by the user into a flat list (folders are walked, symlinks and
/// junctions are skipped). On failure returns an empty list and fills `error`.
QVector<ShareFile> expandPaths(const QStringList& paths, QString* error);

QByteArray encodeOffer(const QVector<ShareFile>& files);
/// Parses and validates an offer: sizes non-negative, every path safe, at most kMaxFilesPerOffer entries.
bool decodeOffer(const QByteArray& payload, QVector<ShareFile>* files, qint64* totalBytes, QString* error);

/// `base` if free, otherwise "name (2).ext", "name (3).ext"... -- received files never overwrite anything.
QString nonCollidingPath(const QString& base);

} // namespace rc::share
