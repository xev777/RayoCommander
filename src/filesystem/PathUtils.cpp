// SPDX-License-Identifier: GPL-3.0-or-later
#include "filesystem/PathUtils.h"

#include <QFileInfo>

#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif

namespace rc::filesystem {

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

} // namespace rc::filesystem
