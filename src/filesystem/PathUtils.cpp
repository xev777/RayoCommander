// SPDX-License-Identifier: GPL-3.0-or-later
#include "filesystem/PathUtils.h"

#include <QDir>
#include <QFileInfo>

#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif

namespace rc::filesystem {

bool isSafeExtractionPath(const QString& destDir, const QString& entryRelativePath) {
    if (entryRelativePath.isEmpty())
        return false;

    const QString normalizedSeparators = QString(entryRelativePath).replace(QLatin1Char('\\'), QLatin1Char('/'));

    // QDir::isAbsolutePath() only recognizes a leading "C:" drive letter as absolute
    // when actually running on Windows -- but a malicious archive can be crafted on any
    // platform and later extracted on Windows, so this check has to be host-independent:
    // an entry starting with a drive letter is always treated as absolute/unsafe, not
    // just when the check happens to run on Windows itself.
    const bool looksLikeDriveLetter = normalizedSeparators.size() >= 2 && normalizedSeparators[0].isLetter()
        && normalizedSeparators[1] == QLatin1Char(':');
    if (QDir::isAbsolutePath(entryRelativePath) || looksLikeDriveLetter || normalizedSeparators.startsWith(QLatin1Char('/')))
        return false; // e.g. "/etc/passwd" or "C:/Windows/evil.dll"

    // Reject any ".." path segment outright rather than trying to reason about how many
    // levels it climbs -- simplest rule that can't be tricked by a creative mix of
    // separators, and cheap since archives never legitimately need it.
    const QStringList segments = normalizedSeparators.split(QLatin1Char('/'), Qt::SkipEmptyParts);
    if (segments.contains(QStringLiteral("..")))
        return false;

    // Belt and suspenders: also verify the resolved absolute path is still inside
    // destDir after QDir's own normalization, in case some other traversal trick slips
    // past the segment check above.
    const QString base = QDir::cleanPath(QFileInfo(destDir).absoluteFilePath());
    const QString resolved = QDir::cleanPath(QDir(base).filePath(entryRelativePath));
    return resolved == base || resolved.startsWith(base + QLatin1Char('/'));
}

bool isSymlinkOrJunction(const QString& absolutePath) {
    QFileInfo info(absolutePath);
    if (info.isSymLink())
        return true;

#ifdef Q_OS_WIN
    // NTFS junctions aren't always reported by QFileInfo::isSymLink(); check the
    // reparse-point attribute directly so we don't accidentally follow one.
    const auto attrs = GetFileAttributesW(reinterpret_cast<LPCWSTR>(absolutePath.utf16()));
    if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_REPARSE_POINT))
        return true;
#endif

    return false;
}

bool isSystemProtected(const QString& absolutePath) {
#ifdef Q_OS_WIN
    const auto attrs = GetFileAttributesW(reinterpret_cast<LPCWSTR>(absolutePath.utf16()));
    return attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_SYSTEM);
#else
    Q_UNUSED(absolutePath);
    return false;
#endif
}

} // namespace rc::filesystem
