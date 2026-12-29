// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "operations/CopyOptions.h"
#include "operations/CopyProgress.h"
#include "operations/RateLimiter.h"

#include <QElapsedTimer>
#include <QMutex>
#include <QObject>
#include <QThreadPool>
#include <QVector>
#include <atomic>
#include <memory>

namespace rc::operations {

/// Async, off-UI-thread copy engine for F5. Ports the parallel-copy strategy already
/// validated in RayoCopy.Core (C#): enumerate the full file list up front, skip
/// symlinks/junctions while walking, then copy many files concurrently via a bounded
/// QThreadPool instead of one file at a time, because small-file throughput is bound
/// by per-file latency, not disk bandwidth.
///
/// CopyJob itself lives on whatever thread constructs it (the UI thread, in practice).
/// Worker threads never touch it directly -- QMetaObject::invokeMethod with
/// Qt::QueuedConnection marshals every completion back onto CopyJob's own thread, where
/// progressChanged/finished are emitted. Callers must not delete the job until
/// finished() has fired.
class CopyJob : public QObject {
    Q_OBJECT
public:
    /// sourcePaths: absolute paths of the top-level selected files/directories.
    /// destinationDir: where they land -- a directory becomes a same-named subfolder of
    /// destinationDir, a file lands directly in it (matches Explorer/RayoCopy paste semantics).
    CopyJob(QVector<QString> sourcePaths, QString destinationDir, CopyOptions options,
            QObject* parent = nullptr);

    void start();
    void cancel();

    /// Cooperative pause: in-flight workers finish whatever chunk they're mid-write on,
    /// then block (checking cancel too, so pause never prevents cancelling) until
    /// resume() or cancel(). Part of "Administrador de cola de transferencias" --
    /// pausing one transfer to let another in the queue (or the rest of the system) have
    /// the disk for a while.
    void pause();
    void resume();
    bool isPaused() const { return m_paused->load(std::memory_order_relaxed); }

    /// 0 = unlimited. Safe to change live, including while the job is running/paused.
    void setSpeedLimitBytesPerSecond(qint64 bytesPerSecond) { m_rateLimiter->setLimitBytesPerSecond(bytesPerSecond); }
    qint64 speedLimitBytesPerSecond() const { return m_rateLimiter->limitBytesPerSecond(); }

    /// Called back from a worker thread via QMetaObject::invokeMethod(..., QueuedConnection)
    /// -- public because CopyFileRunnable (a free function's worth of logic living in an
    /// anonymous namespace in the .cpp) needs to reach it. Not meant for direct use.
    /// `dest` is the *actual* destination the file was written to (post-rename-on-conflict
    /// if that applied); only meaningful when `ok` is true.
    void handleFileCompleted(qint64 bytesCopied, qint64 bytesProcessed, bool ok, const QString& path,
                              const QString& dest, const QString& message);

    /// Called (queued, throttled) while a chunked copy is in progress, so the "current
    /// file" bar in the UI moves smoothly on large files instead of jumping straight
    /// from 0% to 100% the way a single QFile::copy() call would. The actual byte
    /// counters are plain shared atomics the worker updates directly (thread-safe, no
    /// marshaling needed for that part) -- this call's only job is to trigger a
    /// throttled progressChanged emission on CopyJob's own (UI) thread.
    void handleChunkProgress();

signals:
    void progressChanged(rc::operations::CopyProgress progress);
    void fileFailed(rc::operations::CopyError error);
    void finished(rc::operations::CopyResult result);

private:
    struct FileEntry {
        QString sourcePath;
        QString destPath;
        qint64 sizeBytes;
    };

    void enumerate();
    void emitProgress(bool force);
    void finalize();

    QVector<QString> m_sourcePaths;
    QString m_destinationDir;
    CopyOptions m_options;

    QVector<FileEntry> m_files;
    qint64 m_totalBytes = 0;

    std::shared_ptr<std::atomic<bool>> m_cancelled;
    std::shared_ptr<std::atomic<bool>> m_paused;
    std::shared_ptr<RateLimiter> m_rateLimiter = std::make_shared<RateLimiter>();
    std::atomic<qint64> m_filesCompleted{ 0 };
    std::atomic<qint64> m_filesCopied{ 0 };
    std::atomic<qint64> m_bytesCopied{ 0 };
    std::atomic<qint64> m_bytesProcessed{ 0 }; // bytes of finished files, copied or skipped (drives the overall %)

    // Sum of sizes / bytes-written-so-far across files currently mid-copy (added when a
    // runnable starts writing, subtracted -- by that same runnable, its own contribution
    // only -- when it finishes), feeding the "current file" progress bar.
    std::shared_ptr<std::atomic<qint64>> m_inFlightTotalBytes = std::make_shared<std::atomic<qint64>>(0);
    std::shared_ptr<std::atomic<qint64>> m_inFlightBytesCopied = std::make_shared<std::atomic<qint64>>(0);
    QString m_lastCompletedFile;

    QMutex m_errorsMutex;
    QVector<CopyError> m_errors;
    QVector<QPair<QString, QString>> m_completedPairs; // (source, actual dest) -- see CopyResult::completedPairs

    QThreadPool m_pool;
    QElapsedTimer m_progressTimer;
};

} // namespace rc::operations
