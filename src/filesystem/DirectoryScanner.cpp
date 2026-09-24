// SPDX-License-Identifier: GPL-3.0-or-later
#include "filesystem/DirectoryScanner.h"
#include "filesystem/PathUtils.h"

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QThread>

#include <algorithm>

namespace rc::filesystem {

DirectoryScanner::DirectoryScanner(QString path, bool includeHidden, QObject* parent)
    : QObject(parent), m_path(std::move(path)), m_includeHidden(includeHidden),
      m_cancelled(std::make_shared<std::atomic<bool>>(false)) {
    qRegisterMetaType<QVector<rc::filesystem::DirectoryEntry>>();
}

DirectoryScanner::~DirectoryScanner() {
    // Same reasoning as DiskUsageScanner: cancel() lets the worker unwind on its own
    // instead of us blocking on a full directory listing, and wait() guarantees it has
    // genuinely stopped touching m_path/m_cancelled before this object goes away.
    if (m_thread) {
        cancel();
        m_thread->wait();
    }
}

void DirectoryScanner::start() {
    m_thread.reset(QThread::create([this]() {
        QDir dir(m_path);
        QVector<DirectoryEntry> entries;
        const bool exists = dir.exists();

        if (exists) {
            QDir::Filters filters = QDir::AllEntries | QDir::NoDotAndDotDot;
            if (m_includeHidden)
                filters |= QDir::Hidden;

            // QDirIterator (not QDir::entryInfoList()) specifically so cancel() can
            // interrupt the walk between entries -- entryInfoList() is one opaque call
            // with no way to stop it partway through a huge or slow (network) directory.
            QDirIterator it(m_path, filters);
            while (it.hasNext()) {
                if (m_cancelled->load())
                    break;
                it.next();
                const QFileInfo info = it.fileInfo();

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

            // Matches QDir::entryInfoList(..., QDir::DirsFirst)'s ordering (directories
            // first, then case-insensitive name) since that's what DirectoryListing's
            // synchronous path already produces and the panel is expected to look the same
            // regardless of which path loaded it.
            std::sort(entries.begin(), entries.end(), [](const DirectoryEntry& a, const DirectoryEntry& b) {
                if (a.isDir != b.isDir)
                    return a.isDir;
                return a.name.compare(b.name, Qt::CaseInsensitive) < 0;
            });
        }

        const bool cancelled = m_cancelled->load();
        const QString resolvedPath = dir.absolutePath();
        QMetaObject::invokeMethod(
            this,
            [this, exists, cancelled, resolvedPath, entries]() {
                emit finished(exists, resolvedPath, entries, cancelled);
            },
            Qt::QueuedConnection);
    }));
    m_thread->start();
}

void DirectoryScanner::cancel() {
    m_cancelled->store(true);
}

} // namespace rc::filesystem
