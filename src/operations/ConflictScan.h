// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDateTime>
#include <QString>
#include <QStringList>
#include <QVector>

namespace rc::operations {

struct Conflict {
    QString name;          // path relative to the destination folder ("sub/file.txt")
    QString sourcePath;
    QString destPath;
    qint64 sourceSize = 0;
    qint64 destSize = 0;
    QDateTime sourceModified;
    QDateTime destModified;
};

struct ConflictScanResult {
    QVector<Conflict> conflicts;
    /// Sources whose destination is the very same file (copying/moving a file into its own
    /// folder). Overwriting those would truncate the source itself, so the caller must drop
    /// them from the transfer.
    QStringList sameFileSources;
    bool truncated = false; // more than `maxConflicts` were found; the list was cut off
};

/// What a transfer of `sources` into `destDir` would collide with: every file (including
/// files inside source directories, walked recursively without following symlinks/junctions)
/// whose destination already exists. Pure filesystem inspection -- nothing is copied.
ConflictScanResult findConflicts(const QStringList& sources, const QString& destDir, int maxConflicts = 5000);

} // namespace rc::operations
