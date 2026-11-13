// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>
#include <QStringList>

#include <atomic>

namespace rc::filesystem {

/// Folders under `root` that hold no files at all, directly or in any subfolder (a folder that only
/// contains empty folders counts as empty). Only the outermost empty folders are returned -- removing
/// them removes everything inside. Hidden and system files count as content; symbolic links and junctions
/// count as content too and are never followed. `root` itself is never reported.
QStringList findEmptyFolders(const QString& root, const std::atomic<bool>& cancel);

/// True when `dir` and everything inside it holds no files (same rules as findEmptyFolders). Used right
/// before deleting, because something may have been saved there since the search.
bool holdsNoFiles(const QString& dir);

} // namespace rc::filesystem
