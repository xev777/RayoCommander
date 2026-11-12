// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>
#include <QStringList>

namespace rc::operations {

/// Formats the system "tar" (bsdtar/libarchive on Windows 10/11) can write besides ZIP.
enum class ArchiveFormat { SevenZip, TarGz };

/// ".7z" or ".tar.gz"
QString archiveExtension(ArchiveFormat format);

/// Arguments for `tar` that pack `names` (relative to `baseDir`) into `outFile`. A name that starts
/// with "-" or "@" gets a "./" prefix so it can never be taken for an option (or an archive to merge).
QStringList tarCreateArgs(ArchiveFormat format, const QString& outFile, const QString& baseDir, const QStringList& names);

} // namespace rc::operations
