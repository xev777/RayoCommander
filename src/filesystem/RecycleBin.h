// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>

namespace rc::filesystem {

/// Puts a file/folder that was sent to the trash back at `originalPath`.
///
/// Windows: finds the newest Recycle Bin entry with that name and original folder (through the
/// Shell's own Recycle Bin folder) and runs Explorer's "Restore" verb on it. Linux/macOS: moves
/// `pathInTrash` (what QFile::moveToTrash reported) back. Returns true once `originalPath` exists
/// again; false if it could not be found or restored (e.g. the bin was emptied meanwhile).
bool restoreFromTrash(const QString& originalPath, const QString& pathInTrash);

} // namespace rc::filesystem
