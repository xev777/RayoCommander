// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDateTime>
#include <QString>
#include <QVector>

#include <atomic>

namespace rc::filesystem {

enum class SyncStatus {
    Equal,
    OnlyLeft,
    OnlyRight,
    LeftNewer,
    RightNewer,
    Conflict, // same relative path, but a file on one side and a directory on the other
};

struct SyncItem {
    QString relativePath; // '/'-separated, relative to both roots
    SyncStatus status = SyncStatus::Equal;
    qint64 leftSize = 0;
    qint64 rightSize = 0;
    QDateTime leftModified;
    QDateTime rightModified;
};

/// Recursively compares the *files* under two directory trees (symlinks/junctions are
/// never followed, same rule as every other walker in this codebase). Two files with the
/// same size and modification times within 2 s of each other (FAT's own timestamp
/// granularity) count as Equal; otherwise the later one is "newer". Empty directories
/// are not reported -- copying a file creates whatever parent folders it needs. Result is
/// sorted by relative path. `cancel`, if given, is polled between entries.
QVector<SyncItem> compareTrees(const QString& leftRoot, const QString& rightRoot,
                               const std::atomic<bool>* cancel = nullptr);

} // namespace rc::filesystem
