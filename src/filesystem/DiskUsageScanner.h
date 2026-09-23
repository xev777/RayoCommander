// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>
#include <QString>
#include <QVector>
#include <atomic>
#include <memory>

class QThread;

namespace rc::filesystem {

/// One node of the recursive size tree built by DiskUsageScanner: a file (leaf, no
/// children) or a directory (its sizeBytes/fileCount are the *recursive* total of
/// everything under it). Tree, not a flat list, because the treemap needs to nest
/// directories inside directories and the tree list needs to expand them lazily.
struct DiskUsageNode {
    QString name;
    QString absolutePath;
    qint64 sizeBytes = 0;
    int fileCount = 0; // recursive count of files (not directories) under this node
    bool isDir = false;
    // Raw, non-owning: the parent keeps this node alive via its own shared_ptr in
    // `children`, so the pointer is valid for as long as the node itself is.
    DiskUsageNode* parent = nullptr;
    QVector<std::shared_ptr<DiskUsageNode>> children; // sorted by sizeBytes, descending
};

/// Background recursive directory-size scanner for the "Espacio en disco" visual map
/// (DiskUsageDialog/TreemapWidget). Walks the tree exactly once on a dedicated worker
/// thread -- not QThreadPool, since a single sequential filesystem walk doesn't benefit
/// from parallel workers the way F5's many-small-files copy does, and on a network share
/// hammering it with concurrent enumeration requests would likely be counterproductive
/// anyway -- so the UI thread (and the rest of the app) stays responsive during a scan of
/// a large tree, unlike Windows Explorer's own "Calculating size..." dialog which blocks.
///
/// Follows the same cross-thread signal-marshaling approach as operations::CopyJob:
/// the scanner object itself stays on the UI thread; the actual walk runs in a plain
/// QThread lambda and posts back to `this` via QMetaObject::invokeMethod(...,
/// Qt::QueuedConnection), so progress/finished are always emitted on the UI thread no
/// matter which thread produced them.
class DiskUsageScanner : public QObject {
    Q_OBJECT
public:
    explicit DiskUsageScanner(QString rootPath, QObject* parent = nullptr);
    ~DiskUsageScanner() override;

    void start();

    /// Cooperative cancellation: the walk checks this between entries and unwinds,
    /// reporting whatever partial tree it had built so far via finished(..., true).
    void cancel();

signals:
    /// Throttled to roughly every 150ms (not every file) so the UI thread isn't flooded
    /// with cross-thread calls during a scan of a huge tree.
    void progress(qint64 bytesScanned, qint64 filesScanned, const QString& currentPath);
    void finished(std::shared_ptr<rc::filesystem::DiskUsageNode> root, bool wasCancelled);

private:
    std::shared_ptr<DiskUsageNode> scanDirectory(const QString& absolutePath, const QString& name,
                                                  DiskUsageNode* parent);
    void maybeReportProgress(const QString& currentPath, bool force);

    QString m_rootPath;
    std::unique_ptr<QThread> m_thread;
    std::shared_ptr<std::atomic<bool>> m_cancelled;

    qint64 m_bytesScanned = 0; // only ever touched from the worker thread
    qint64 m_filesScanned = 0;
    qint64 m_lastProgressMs = 0;
};

} // namespace rc::filesystem

Q_DECLARE_METATYPE(std::shared_ptr<rc::filesystem::DiskUsageNode>)
