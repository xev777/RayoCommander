// SPDX-License-Identifier: GPL-3.0-or-later
#include "filesystem/DirectorySync.h"
#include "filesystem/PathUtils.h"

#include <QDir>
#include <QFileInfo>
#include <QHash>

#include <algorithm>
#include <cstdlib>
#include <functional>

namespace rc::filesystem {

namespace {

struct Node {
    bool isDir = false;
    qint64 size = 0;
    QDateTime modified;
};

QHash<QString, Node> scan(const QString& root, const std::atomic<bool>* cancel) {
    QHash<QString, Node> nodes;
    std::function<void(const QString&, const QString&)> walk = [&](const QString& dir, const QString& prefix) {
        const auto infos = QDir(dir).entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System);
        for (const QFileInfo& info : infos) {
            if (cancel && cancel->load())
                return;
            const QString rel = prefix.isEmpty() ? info.fileName() : prefix + QLatin1Char('/') + info.fileName();
            if (info.isDir()) {
                if (isSymlinkOrJunction(info.absoluteFilePath()))
                    continue; // never descend (loop/escape risk); the link itself isn't synced either
                nodes.insert(rel, { true, 0, QDateTime() });
                walk(info.absoluteFilePath(), rel);
            } else {
                nodes.insert(rel, { false, info.size(), info.lastModified() });
            }
        }
    };
    walk(root, QString());
    return nodes;
}

} // namespace

QVector<SyncItem> compareTrees(const QString& leftRoot, const QString& rightRoot, const std::atomic<bool>* cancel) {
    const QHash<QString, Node> left = scan(leftRoot, cancel);
    const QHash<QString, Node> right = scan(rightRoot, cancel);

    QVector<SyncItem> items;
    const auto add = [&items](const QString& rel, SyncStatus status, const Node* l, const Node* r) {
        SyncItem item;
        item.relativePath = rel;
        item.status = status;
        if (l) {
            item.leftSize = l->size;
            item.leftModified = l->modified;
        }
        if (r) {
            item.rightSize = r->size;
            item.rightModified = r->modified;
        }
        items.push_back(std::move(item));
    };

    for (auto it = left.constBegin(); it != left.constEnd(); ++it) {
        const auto other = right.constFind(it.key());
        if (other == right.constEnd()) {
            if (!it->isDir)
                add(it.key(), SyncStatus::OnlyLeft, &*it, nullptr);
        } else if (it->isDir != other->isDir) {
            add(it.key(), SyncStatus::Conflict, &*it, &*other);
        } else if (!it->isDir) {
            const qint64 deltaSecs = it->modified.secsTo(other->modified); // >0: right is later
            if (it->size == other->size && std::abs(deltaSecs) <= 2)
                add(it.key(), SyncStatus::Equal, &*it, &*other);
            else if (deltaSecs > 2)
                add(it.key(), SyncStatus::RightNewer, &*it, &*other);
            else if (deltaSecs < -2)
                add(it.key(), SyncStatus::LeftNewer, &*it, &*other);
            else // same timestamp, different size: no safe "newer" -- flag it rather than guess
                add(it.key(), SyncStatus::Conflict, &*it, &*other);
        }
    }
    for (auto it = right.constBegin(); it != right.constEnd(); ++it) {
        if (!left.contains(it.key()) && !it->isDir)
            add(it.key(), SyncStatus::OnlyRight, nullptr, &*it);
    }

    std::sort(items.begin(), items.end(), [](const SyncItem& a, const SyncItem& b) {
        return a.relativePath.compare(b.relativePath, Qt::CaseInsensitive) < 0;
    });
    return items;
}

} // namespace rc::filesystem
