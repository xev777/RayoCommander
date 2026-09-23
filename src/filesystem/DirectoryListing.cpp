// SPDX-License-Identifier: GPL-3.0-or-later
#include "filesystem/DirectoryListing.h"
#include "filesystem/PathUtils.h"

#include <QDir>
#include <QFileInfo>

namespace rc::filesystem {

bool DirectoryListing::reload(const QString& path, bool includeHidden) {
    QDir dir(path);
    if (!dir.exists())
        return false;

    QDir::Filters filters = QDir::AllEntries | QDir::NoDotAndDotDot;
    if (includeHidden)
        filters |= QDir::Hidden;

    QVector<DirectoryEntry> entries;
    const auto infos = dir.entryInfoList(filters, QDir::DirsFirst);
    entries.reserve(infos.size());

    for (const QFileInfo& info : infos) {
        DirectoryEntry entry;
        entry.name = info.fileName();
        entry.isDir = info.isDir();
        entry.isSymlinkOrJunction = isSymlinkOrJunction(info.absoluteFilePath());
        entry.sizeBytes = entry.isDir ? 0 : info.size();
        entry.modified = info.lastModified();
        entry.isHidden = info.isHidden();
        entry.isSystem = isSystemProtected(info.absoluteFilePath());
        entry.isReadOnly = !info.isWritable();
        entries.push_back(std::move(entry));
    }

    m_path = dir.absolutePath();
    m_entries = std::move(entries);
    return true;
}

} // namespace rc::filesystem
