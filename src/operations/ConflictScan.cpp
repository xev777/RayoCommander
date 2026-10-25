// SPDX-License-Identifier: GPL-3.0-or-later
#include "operations/ConflictScan.h"
#include "filesystem/PathUtils.h"

#include <QDir>
#include <QFileInfo>

#include <functional>

namespace rc::operations {

ConflictScanResult findConflicts(const QStringList& sources, const QString& destDir, int maxConflicts) {
    ConflictScanResult result;
    const QDir dest(destDir);

    const auto consider = [&](const QFileInfo& src, const QString& relName) {
        const QFileInfo dst(dest.filePath(relName));
        if (!dst.exists() || dst.isDir())
            return;
        if (QFileInfo(src.canonicalFilePath()) == QFileInfo(dst.canonicalFilePath())) {
            result.sameFileSources << src.absoluteFilePath();
            return;
        }
        if (result.conflicts.size() >= maxConflicts) {
            result.truncated = true;
            return;
        }
        Conflict c;
        c.name = relName;
        c.sourcePath = src.absoluteFilePath();
        c.destPath = dst.absoluteFilePath();
        c.sourceSize = src.size();
        c.destSize = dst.size();
        c.sourceModified = src.lastModified();
        c.destModified = dst.lastModified();
        result.conflicts.push_back(std::move(c));
    };

    std::function<void(const QString&, const QString&)> walk = [&](const QString& dir, const QString& relPrefix) {
        const auto infos = QDir(dir).entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System);
        for (const QFileInfo& info : infos) {
            const QString rel = relPrefix + QLatin1Char('/') + info.fileName();
            if (info.isDir()) {
                if (!filesystem::isSymlinkOrJunction(info.absoluteFilePath()))
                    walk(info.absoluteFilePath(), rel);
            } else {
                consider(info, rel);
            }
        }
    };

    for (const QString& path : sources) {
        const QFileInfo info(path);
        if (info.isDir()) {
            if (!filesystem::isSymlinkOrJunction(info.absoluteFilePath()))
                walk(info.absoluteFilePath(), info.fileName());
        } else {
            consider(info, info.fileName());
        }
    }
    return result;
}

} // namespace rc::operations
