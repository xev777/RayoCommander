// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

#include <atomic>
#include <functional>

namespace rc::filesystem {

/// Files with exactly the same content.
struct DuplicateGroup {
    qint64 size = 0;
    QStringList paths; ///< oldest modification time first
    qint64 wastedBytes() const { return size * (paths.size() - 1); }
};

/// Where the search is: "listing" (walking folders), "comparing" (reading the candidates).
using DuplicateProgress = std::function<void(const QString& phase, qint64 done, qint64 total)>;

/// Finds files with identical content under `root` (subfolders included). Cheap checks first: same size,
/// then the same first 64 KB, and only then a full SHA-256 -- so most files are never read completely.
/// Symbolic links and junctions are not followed and empty files are ignored. `cancel` can be set from
/// another thread; the groups found so far are returned. Biggest waste first.
QVector<DuplicateGroup> findDuplicates(const QString& root, qint64 minSize, const std::atomic<bool>& cancel,
                                       const DuplicateProgress& progress = {});

} // namespace rc::filesystem
