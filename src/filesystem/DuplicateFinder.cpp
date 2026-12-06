// SPDX-License-Identifier: GPL-3.0-or-later
#include "filesystem/DuplicateFinder.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QMap>
#include <QSet>

#include <algorithm>

namespace rc::filesystem {

namespace {

constexpr qint64 kPrefixBytes = 64 * 1024;

/// SHA-256 of the first `limit` bytes (or of the whole file when limit < 0). Empty on read errors.
QByteArray hashOf(const QString& path, qint64 limit, const std::atomic<bool>& cancel) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    QCryptographicHash hash(QCryptographicHash::Sha256);
    qint64 remaining = limit;
    while (!file.atEnd() && (limit < 0 || remaining > 0)) {
        if (cancel.load(std::memory_order_relaxed))
            return {}; // Stop must not wait for a multi-GB file to finish hashing
        const QByteArray buffer = file.read(limit < 0 ? (1 << 20) : qMin<qint64>(1 << 20, remaining));
        if (buffer.isEmpty())
            return {};
        hash.addData(buffer);
        remaining -= buffer.size();
    }
    return hash.result();
}

} // namespace

QVector<DuplicateGroup> findDuplicates(const QString& root, qint64 minSize, const std::atomic<bool>& cancel,
                                       const DuplicateProgress& progress) {
    // 1) Walk: group by size. Links are skipped so a loop or a link out of the folder is never followed.
    QMap<qint64, QStringList> bySize;
    QSet<QString> seen;
    qint64 listed = 0;
    QDirIterator it(root, QDir::Files | QDir::Hidden | QDir::NoSymLinks | QDir::NoDotAndDotDot,
                    QDirIterator::Subdirectories);
    while (it.hasNext()) {
        if (cancel.load(std::memory_order_relaxed))
            return {};
        const QString path = it.next();
        const QFileInfo info = it.fileInfo();
        if (info.isSymLink() || info.size() < qMax<qint64>(1, minSize))
            continue;
        const QString canonical = info.canonicalFilePath();
        if (seen.contains(canonical))
            continue;
        seen.insert(canonical);
        bySize[info.size()].append(path);
        if (progress && (++listed % 500) == 0)
            progress(QStringLiteral("listing"), listed, 0);
    }

    qint64 total = 0;
    for (auto g = bySize.cbegin(); g != bySize.cend(); ++g)
        if (g.value().size() > 1)
            total += g.value().size();

    // 2) Same size -> same first 64 KB -> same full hash.
    QVector<DuplicateGroup> result;
    qint64 done = 0;
    for (auto g = bySize.cbegin(); g != bySize.cend(); ++g) {
        const QStringList& sameSize = g.value();
        if (sameSize.size() < 2)
            continue;
        QHash<QByteArray, QStringList> byPrefix;
        for (const QString& path : sameSize) {
            if (cancel.load(std::memory_order_relaxed))
                return result;
            const QByteArray h = hashOf(path, kPrefixBytes, cancel);
            if (!h.isEmpty())
                byPrefix[h].append(path);
            if (progress)
                progress(QStringLiteral("comparing"), ++done, total);
        }
        for (auto p = byPrefix.cbegin(); p != byPrefix.cend(); ++p) {
            if (p.value().size() < 2)
                continue;
            QHash<QByteArray, QStringList> byFull;
            for (const QString& path : p.value()) {
                if (cancel.load(std::memory_order_relaxed))
                    return result;
                // A file no longer than the prefix was already hashed completely.
                const QByteArray h = g.key() <= kPrefixBytes ? hashOf(path, kPrefixBytes, cancel) : hashOf(path, -1, cancel);
                if (!h.isEmpty())
                    byFull[h].append(path);
            }
            for (auto f = byFull.cbegin(); f != byFull.cend(); ++f) {
                if (f.value().size() < 2)
                    continue;
                DuplicateGroup group;
                group.size = g.key();
                group.paths = f.value();
                std::sort(group.paths.begin(), group.paths.end(), [](const QString& a, const QString& b) {
                    const QDateTime ta = QFileInfo(a).lastModified();
                    const QDateTime tb = QFileInfo(b).lastModified();
                    return ta != tb ? ta < tb : a < b;
                });
                result.append(group);
            }
        }
    }
    std::sort(result.begin(), result.end(),
              [](const DuplicateGroup& a, const DuplicateGroup& b) { return a.wastedBytes() > b.wastedBytes(); });
    return result;
}

} // namespace rc::filesystem
