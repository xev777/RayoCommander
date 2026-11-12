// SPDX-License-Identifier: GPL-3.0-or-later
#include "operations/ArchiveCreate.h"

namespace rc::operations {

QString archiveExtension(ArchiveFormat format) {
    return format == ArchiveFormat::SevenZip ? QStringLiteral(".7z") : QStringLiteral(".tar.gz");
}

QStringList tarCreateArgs(ArchiveFormat format, const QString& outFile, const QString& baseDir, const QStringList& names) {
    QStringList args;
    if (format == ArchiveFormat::SevenZip)
        args << QStringLiteral("--format") << QStringLiteral("7zip") << QStringLiteral("-cf") << outFile;
    else
        args << QStringLiteral("-czf") << outFile;
    args << QStringLiteral("-C") << baseDir;
    for (const QString& name : names)
        // "-x" would be read as an option and "@x" as "copy the entries of archive x" (bsdtar): neutralise both.
        args << ((name.startsWith(QLatin1Char('-')) || name.startsWith(QLatin1Char('@'))) ? QStringLiteral("./") + name : name);
    return args;
}

} // namespace rc::operations
