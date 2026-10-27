// SPDX-License-Identifier: GPL-3.0-or-later
#include "filesystem/DiskUsageScanner.h"
#include "filesystem/PathUtils.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QThread>

#include <algorithm>

namespace rc::filesystem {

DiskUsageScanner::DiskUsageScanner(QString rootPath, QObject* parent)
    : QObject(parent), m_rootPath(std::move(rootPath)), m_cancelled(std::make_shared<std::atomic<bool>>(false)) {
    qRegisterMetaType<std::shared_ptr<rc::filesystem::DiskUsageNode>>();
}

DiskUsageScanner::~DiskUsageScanner() {
    // Safe even mid-scan: cancel() flips the flag the worker checks between entries, and
    // wait() blocks until its QThread::create() lambda actually returns, so the scanner
    // (and its m_cancelled/m_bytesScanned members the lambda still references) is never
    // destroyed while the worker thread could still touch it.
    if (m_thread) {
        cancel();
        m_thread->wait();
    }
}

void DiskUsageScanner::start() {
    // QThread::create()'s callable runs *in* the new thread (unlike connecting a signal
    // to a slot on `this`, which -- since `this` never leaves the UI thread -- would just
    // get queued back onto the UI thread and defeat the whole point).
    m_thread.reset(QThread::create([this]() {
        QFileInfo rootInfo(m_rootPath);
        std::shared_ptr<DiskUsageNode> root;
        if (rootInfo.exists()) {
            const QString name = rootInfo.fileName().isEmpty() ? m_rootPath : rootInfo.fileName();
            if (rootInfo.isDir()) {
                root = scanDirectory(rootInfo.absoluteFilePath(), name, nullptr);
            } else {
                root = std::make_shared<DiskUsageNode>();
                root->name = name;
                root->absolutePath = rootInfo.absoluteFilePath();
                root->isDir = false;
                root->sizeBytes = rootInfo.size();
                root->fileCount = 1;
            }
        }
        maybeReportProgress(m_rootPath, true);

        const bool cancelled = m_cancelled->load();
        QMetaObject::invokeMethod(
            this, [this, root, cancelled]() { emit finished(root, cancelled); }, Qt::QueuedConnection);
    }));
    m_thread->start();
}

void DiskUsageScanner::cancel() {
    m_cancelled->store(true);
}

QString DiskUsageNode::path() const {
    if (isAggregate)
        return {};
    if (!absolutePath.isEmpty())
        return absolutePath; // the root
    if (!parent)
        return name;
    const QString base = parent->path();
    if (base.isEmpty())
        return {};
    return base.endsWith(QLatin1Char('/')) ? base + name : base + QLatin1Char('/') + name;
}

std::shared_ptr<DiskUsageNode> DiskUsageScanner::scanDirectory(const QString& absolutePath, const QString& name,
                                                                DiskUsageNode* parent) {
    auto node = std::make_shared<DiskUsageNode>();
    node->name = name;
    if (!parent)
        node->absolutePath = absolutePath; // children rebuild theirs from the chain (see DiskUsageNode::path)
    node->isDir = true;
    node->parent = parent;
    if (!parent)
        m_rootBeingBuilt = node.get(); // the one and only top-level call -- see the header comment

    if (m_cancelled->load())
        return node;

    QDir dir(absolutePath);
    // Hidden + System so the total genuinely matches what's on disk (a folder full of
    // hidden dotfiles or Windows system files shouldn't quietly vanish from the map) --
    // this mirrors what the map is *for* (finding what's eating space), even though the
    // panel view itself defaults to hiding these.
    const QDir::Filters filters = QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System;
    const auto infos = dir.entryInfoList(filters, QDir::NoSort);

    node->children.reserve(infos.size());
    qint64 smallBytes = 0;
    int smallCount = 0;
    for (const QFileInfo& info : infos) {
        if (m_cancelled->load())
            break;

        const QString childPath = info.absoluteFilePath();
        if (info.isDir() && !isSymlinkOrJunction(childPath)) {
            auto childNode = scanDirectory(childPath, info.fileName(), node.get());
            node->sizeBytes += childNode->sizeBytes;
            node->fileCount += childNode->fileCount;
            node->children.push_back(std::move(childNode));
        } else {
            // A plain file, or a symlink/junction -- counted as its own (usually tiny)
            // entry but never descended into, same rule DirectoryListing/CopyJob use: a
            // junction pointing at an ancestor would otherwise recurse forever, and one
            // pointing outside the scanned tree would silently pull in space that isn't
            // really "under" this folder.
            const qint64 fileSize = info.size();
            if (fileSize < kSmallFileBytes) {
                // Counted in every total, but folded into one node per folder instead of one node each.
                smallBytes += fileSize;
                ++smallCount;
                node->sizeBytes += fileSize;
                node->fileCount += 1;
                ++m_filesScanned;
                m_bytesScanned += fileSize;
                maybeReportProgress(childPath, false);
                maybeEmitPartialTree(false);
                continue;
            }
            auto leaf = std::make_shared<DiskUsageNode>();
            leaf->name = info.fileName();
            leaf->isDir = false;
            leaf->parent = node.get();
            leaf->sizeBytes = info.size();
            leaf->fileCount = 1;

            node->sizeBytes += leaf->sizeBytes;
            node->fileCount += leaf->fileCount;
            ++m_filesScanned;
            m_bytesScanned += leaf->sizeBytes;
            // Everything that reads `leaf` must happen before this move -- a moved-from
            // shared_ptr is empty, and dereferencing it afterwards is undefined behavior.
            node->children.push_back(std::move(leaf));
        }
        maybeReportProgress(childPath, false);
        maybeEmitPartialTree(false);
    }

    if (smallCount > 0) {
        auto aggregate = std::make_shared<DiskUsageNode>();
        aggregate->name = QObject::tr("(%1 archivos pequeños)").arg(smallCount);
        aggregate->isDir = false;
        aggregate->isAggregate = true;
        aggregate->parent = node.get();
        aggregate->sizeBytes = smallBytes;
        aggregate->fileCount = smallCount;
        node->children.push_back(std::move(aggregate));
    }

    std::sort(node->children.begin(), node->children.end(),
              [](const std::shared_ptr<DiskUsageNode>& a, const std::shared_ptr<DiskUsageNode>& b) {
                  return a->sizeBytes > b->sizeBytes;
              });
    return node;
}

void DiskUsageScanner::maybeReportProgress(const QString& currentPath, bool force) {
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (!force && now - m_lastProgressMs < 150)
        return;
    m_lastProgressMs = now;

    const qint64 bytes = m_bytesScanned;
    const qint64 files = m_filesScanned;
    QMetaObject::invokeMethod(
        this, [this, bytes, files, currentPath]() { emit progress(bytes, files, currentPath); }, Qt::QueuedConnection);
}

void DiskUsageScanner::maybeEmitPartialTree(bool force) {
    if (!m_rootBeingBuilt)
        return;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (!force && now - m_lastPartialTreeMs < 500)
        return;
    m_lastPartialTreeMs = now;

    // A snapshot, not a live reference into the tree still being built: copies the root's
    // own current totals by value, and its `children` *container* -- not a deep copy of
    // every descendant, just the QVector<shared_ptr<>> itself. That's enough to be safe:
    // a child is only ever appended to `children` once its whole subtree has finished
    // scanning (see the "Everything that reads `leaf`..." comment below), so every
    // shared_ptr in this copied vector points at something the worker thread will never
    // mutate again, however much scanning it still has left to do elsewhere in the tree.
    auto snapshot = std::make_shared<DiskUsageNode>();
    snapshot->name = m_rootBeingBuilt->name;
    snapshot->absolutePath = m_rootBeingBuilt->absolutePath;
    snapshot->isDir = m_rootBeingBuilt->isDir;
    snapshot->sizeBytes = m_rootBeingBuilt->sizeBytes;
    snapshot->fileCount = m_rootBeingBuilt->fileCount;
    snapshot->children = m_rootBeingBuilt->children;
    QMetaObject::invokeMethod(
        this, [this, snapshot]() { emit partialTree(snapshot); }, Qt::QueuedConnection);
}

} // namespace rc::filesystem
