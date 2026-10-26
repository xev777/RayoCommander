// SPDX-License-Identifier: GPL-3.0-or-later
#include "filesystem/DirectoryScanner.h"
#include "filesystem/PathUtils.h"

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QThread>

#include <algorithm>

#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif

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
        // "exists" here means "can be listed": a folder that is there but unreadable (access denied,
        // offline drive) must report failure, not silently come back as an empty listing.
        bool exists = dir.exists() && QFileInfo(m_path).isReadable();

        if (exists) {
            QDir::Filters filters = QDir::AllEntries | QDir::NoDotAndDotDot;
            if (m_includeHidden)
                filters |= QDir::Hidden;

            // QDirIterator (not QDir::entryInfoList()) specifically so cancel() can
            // interrupt the walk between entries -- entryInfoList() is one opaque call
            // with no way to stop it partway through a huge or slow (network) directory.
#ifdef Q_OS_WIN
            // Fast path: one FindFirstFileEx/FindNextFile pass already returns every field
            // we show -- attributes, size, mtime, reparse tag. The generic path below costs
            // several extra syscalls per entry (a second stat for isSymLink, two
            // GetFileAttributes, an access check for isWritable), which on a 4,500-file
            // folder was ~2 s -- and far worse under antivirus or on OneDrive/network paths.
            WIN32_FIND_DATAW fd;
            const QString pattern = QDir::toNativeSeparators(m_path) + QStringLiteral("\\*");
            HANDLE h = FindFirstFileExW(reinterpret_cast<LPCWSTR>(pattern.utf16()), FindExInfoBasic, &fd,
                                        FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH);
            if (h == INVALID_HANDLE_VALUE) {
                exists = false; // ERROR_ACCESS_DENIED, network path gone, ...
            } else {
                constexpr qint64 kEpochDiff100ns = 116444736000000000LL; // 1601 -> 1970
                do {
                    if (m_cancelled->load())
                        break;
                    const QString name = QString::fromWCharArray(fd.cFileName);
                    if (name == QLatin1String(".") || name == QLatin1String(".."))
                        continue;
                    const DWORD attrs = fd.dwFileAttributes;
                    if ((attrs & FILE_ATTRIBUTE_HIDDEN) && !m_includeHidden)
                        continue;

                    DirectoryEntry entry;
                    entry.name = name;
                    entry.isDir = (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0;
                    // dwReserved0 holds the reparse tag. Only real symlinks and junctions
                    // count as links: OneDrive "Files On-Demand" placeholders are reparse
                    // points too, and flagging every cloud file as a link was just noise.
                    entry.isSymlinkOrJunction = (attrs & FILE_ATTRIBUTE_REPARSE_POINT)
                                                && (fd.dwReserved0 == IO_REPARSE_TAG_SYMLINK
                                                    || fd.dwReserved0 == IO_REPARSE_TAG_MOUNT_POINT);
                    entry.sizeBytes = entry.isDir
                                          ? 0
                                          : (static_cast<qint64>(fd.nFileSizeHigh) << 32) | fd.nFileSizeLow;
                    const qint64 ft = (static_cast<qint64>(fd.ftLastWriteTime.dwHighDateTime) << 32)
                                      | fd.ftLastWriteTime.dwLowDateTime;
                    entry.modified = QDateTime::fromMSecsSinceEpoch((ft - kEpochDiff100ns) / 10000);
                    entry.isHidden = (attrs & FILE_ATTRIBUTE_HIDDEN) != 0;
                    entry.isSystem = (attrs & FILE_ATTRIBUTE_SYSTEM) != 0;
                    entry.isReadOnly = (attrs & FILE_ATTRIBUTE_READONLY) != 0;
                    entries.push_back(std::move(entry));
                } while (FindNextFileW(h, &fd));
                FindClose(h);
            }
#else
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
#endif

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
