// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>
#include <QVector>
#include <functional>

namespace rc::ui {

/// F9 -> Archivos -> Comprimir a ZIP.../Extraer aquí. Built on Qt's own QZipReader/
/// QZipWriter (QtGui private API -- undocumented and not ABI-stable across Qt versions,
/// but it avoids pulling in a whole new third-party archive library just for this) so
/// there's zero new external dependency. Runs synchronously on the calling (UI) thread,
/// pumping the event loop periodically like the existing split/join-file operations do --
/// not a full async job like CopyJob, which would be overkill for what's meant to be an
/// occasional, secondary operation.

/// Called after each entry is processed with (entries done so far, total entries).
/// Return false to cancel -- the operation stops as soon as possible and returns false
/// with an empty *errorMessage (cancellation isn't reported as an error).
using ZipProgressCallback = std::function<bool(int, int)>;

/// compressionLevel: 0 stores without compressing (fast); any value above that asks
/// QZipWriter to always compress. QZipWriter doesn't expose a graduated 1-9 DEFLATE
/// level the way zlib itself does, so this is intentionally a two-way switch, not a
/// true numeric level.
bool compressToZip(const QString& zipPath, const QVector<QString>& sourcePaths, int compressionLevel,
                    QString* errorMessage, const ZipProgressCallback& onProgress = {});

/// Extracts every entry of `zipPath` into `destDir`, which must already exist. Rejects
/// (aborting the whole extraction) the first entry whose path would land outside
/// destDir -- see filesystem::isSafeExtractionPath -- and skips symlink entries
/// entirely rather than recreating them, so a crafted archive can't use a symlink
/// planted early to redirect a later entry's write outside destDir. Also refuses an
/// entry whose declared size is wildly disproportionate (a "zip bomb").
bool extractZip(const QString& zipPath, const QString& destDir, QString* errorMessage,
                 const ZipProgressCallback& onProgress = {});

} // namespace rc::ui
