// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "filesystem/DirectoryEntry.h"

#include <QObject>
#include <QString>
#include <QVector>
#include <atomic>
#include <memory>

class QThread;

namespace rc::filesystem {

/// Background, one-shot enumerator for a single directory's immediate children -- the
/// async counterpart to DirectoryListing::reload(), used so opening a folder with
/// hundreds of thousands of entries doesn't block the UI thread (PanelTableModel's view
/// is already virtualized by QAbstractTableModel/QTableView, so once the entries land the
/// panel renders in O(visible rows) regardless of total count; this class is what makes
/// *getting* those entries not stall the app first).
///
/// Follows the same cross-thread pattern as DiskUsageScanner/CopyJob: the scanner object
/// itself stays on the UI thread; the walk runs in a plain QThread::create() lambda and
/// posts the result back via QMetaObject::invokeMethod(..., Qt::QueuedConnection). Unlike
/// QDir::entryInfoList() (one call, all-or-nothing), this walks via QDirIterator so
/// cancel() can actually interrupt a slow scan (e.g. a large or unresponsive network
/// share) between entries instead of waiting for the whole directory to finish listing.
class DirectoryScanner : public QObject {
    Q_OBJECT
public:
    explicit DirectoryScanner(QString path, bool includeHidden, QObject* parent = nullptr);
    ~DirectoryScanner() override;

    void start();

    /// Cooperative cancellation: the walk checks this between entries. Also called from
    /// the destructor, so replacing an in-flight scan with a new one (rapid navigation)
    /// never lets a stale result land after a newer one.
    void cancel();

signals:
    void finished(bool ok, const QString& resolvedPath, QVector<rc::filesystem::DirectoryEntry> entries,
                  bool wasCancelled);

private:
    QString m_path;
    bool m_includeHidden;
    std::unique_ptr<QThread> m_thread;
    std::shared_ptr<std::atomic<bool>> m_cancelled;
};

} // namespace rc::filesystem
