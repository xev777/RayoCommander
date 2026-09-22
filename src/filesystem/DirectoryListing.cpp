// SPDX-License-Identifier: GPL-3.0-or-later
#include "filesystem/DirectoryListing.h"
#include "filesystem/PathUtils.h"

#include <QDir>
#include <QFileInfo>

namespace rc::filesystem {

bool DirectoryListing::reload(const QString& path) {
    QDir dir(path);
    if (!dir.exists())
        return false;

    QVector<DirectoryEntry> entries;
    const auto infos = dir.entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot, QDir::DirsFirst);
    entries.reserve(infos.size());

    for (const QFileInfo& info : infos) {
        DirectoryEntry entry;
        entry.name = info.fileName();
        entry.isDir = info.isDir();
        entry.isSymlinkOrJunction = isSymlinkOrJunction(info.absoluteFilePath());
        entry.sizeBytes = entry.isDir ? 0 : info.size();
        entry.modified = info.lastModified();
        entries.push_back(std::move(entry));
    }

    m_path = dir.absolutePath();
    m_entries = std::move(entries);
    return true;
}

} // namespace rc::filesystem
