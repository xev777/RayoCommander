// SPDX-License-Identifier: GPL-3.0-or-later
#include "operations/CopyJob.h"
#include "filesystem/ErrorMessages.h"
#include "filesystem/PathUtils.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QMetaObject>
#include <QLocale>
#include <QRunnable>
#include <QStorageInfo>

#ifdef Q_OS_WIN
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#  include <winioctl.h>
#endif
#include <QStorageInfo>
#include <QStack>
#include <QThread>

namespace rc::operations {

namespace {

/// True when `path` lives on a removable or USB-attached drive (flash drive, memory card, external
/// USB disk or SSD). Only Windows tells this apart cheaply; elsewhere it reports false and the
/// normal parallelism applies.
bool isRemovableDrive(const QString& path) {
#ifdef Q_OS_WIN
    const QString root = QStorageInfo(path).rootPath(); // e.g. "E:/"
    if (root.isEmpty())
        return false;
    const std::wstring wroot = QDir::toNativeSeparators(root).toStdWString();
    if (GetDriveTypeW(wroot.c_str()) == DRIVE_REMOVABLE)
        return true;

    // External USB hard disks and SSDs report DRIVE_FIXED, so also ask the storage stack which bus
    // the volume sits on. Opening with no access rights needs no administrator privileges.
    if (root.size() < 2 || root.at(1) != QLatin1Char(':'))
        return false; // UNC share or mount point: not a plain drive letter
    const std::wstring device = QStringLiteral("\\\\.\\%1:").arg(root.at(0)).toStdWString();
    const HANDLE handle = CreateFileW(device.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                                      0, nullptr);
    if (handle == INVALID_HANDLE_VALUE)
        return false;
    STORAGE_PROPERTY_QUERY query{};
    query.PropertyId = StorageDeviceProperty;
    query.QueryType = PropertyStandardQuery;
    alignas(STORAGE_DEVICE_DESCRIPTOR) BYTE buffer[1024] = {};
    DWORD returned = 0;
    const BOOL ok = DeviceIoControl(handle, IOCTL_STORAGE_QUERY_PROPERTY, &query, sizeof(query), buffer,
                                    sizeof(buffer), &returned, nullptr);
    CloseHandle(handle);
    if (!ok || returned < sizeof(STORAGE_DEVICE_DESCRIPTOR))
        return false;
    return reinterpret_cast<const STORAGE_DEVICE_DESCRIPTOR*>(buffer)->BusType == BusTypeUsb;
#else
    Q_UNUSED(path)
    return false;
#endif
}

/// Removes `path` and any subdirectory of it that's actually empty, bottom-up, but
/// never touches a file. Used to sweep leftover source directories after a move: files
/// that succeeded are already gone (CopyFileRunnable removed each one right after its
/// own copy), but a Skip-policy conflict leaves its source file in place -- a blind
/// QDir::removeRecursively() would delete that untouched file too, so this walks first
/// and only rmdir()s (which itself refuses a non-empty directory) what's truly empty.
void removeEmptyDirsRecursively(const QString& path) {
    QDir dir(path);
    const auto entries = dir.entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot);
    for (const QFileInfo& entry : entries) {
        if (entry.isDir() && !filesystem::isSymlinkOrJunction(entry.absoluteFilePath()))
            removeEmptyDirsRecursively(entry.absoluteFilePath());
    }
    QDir().rmdir(path);
}

QString findNonCollidingName(const QString& destPath) {
    const QFileInfo info(destPath);
    const QString dir = info.absolutePath();
    const QString name = info.completeBaseName();
    const QString ext = info.suffix();

    for (int n = 2;; ++n) {
        const QString candidate = ext.isEmpty()
            ? QStringLiteral("%1/%2 (%3)").arg(dir, name).arg(n)
            : QStringLiteral("%1/%2 (%3).%4").arg(dir, name).arg(n).arg(ext);
        if (!QFile::exists(candidate))
            return candidate;
    }
}

/// Copies exactly one file on a QThreadPool worker thread, then marshals the result
/// back onto CopyJob's own thread via a queued invokeMethod -- workers never touch
/// CopyJob's state directly. Copies in chunks (not QFile::copy()'s single atomic call)
/// so large files move the "current file" progress bar smoothly instead of jumping
/// straight from 0% to 100%.
class CopyFileRunnable : public QRunnable {
public:
    CopyFileRunnable(CopyJob* job, QString source, QString dest, qint64 sizeBytes,
                      OverwritePolicy overwrite, bool move, std::shared_ptr<std::atomic<bool>> cancelled,
                      std::shared_ptr<std::atomic<bool>> paused, std::shared_ptr<RateLimiter> rateLimiter,
                      std::shared_ptr<std::atomic<qint64>> inFlightTotalBytes,
                      std::shared_ptr<std::atomic<qint64>> inFlightBytesCopied)
        : m_job(job)
        , m_source(std::move(source))
        , m_dest(std::move(dest))
        , m_sizeBytes(sizeBytes)
        , m_overwrite(overwrite)
        , m_move(move)
        , m_cancelled(std::move(cancelled))
        , m_paused(std::move(paused))
        , m_rateLimiter(std::move(rateLimiter))
        , m_inFlightTotalBytes(std::move(inFlightTotalBytes))
        , m_inFlightBytesCopied(std::move(inFlightBytesCopied)) {
        setAutoDelete(true);
    }

    void run() override {
        if (m_cancelled->load(std::memory_order_relaxed)) {
            report(0, false, QStringLiteral("Cancelado"));
            return;
        }

        if (QFile::exists(m_dest)) {
            switch (m_overwrite) {
            case OverwritePolicy::Skip:
                // Counted as "completed" (not an error) but nothing was actually written
                // to m_dest -- must not be recorded as a completed (source, dest) pair,
                // or undo would later try to move/delete a file that was never touched.
                report(0, true, QString(), /*written=*/false);
                return;
            case OverwritePolicy::Rename:
                m_dest = findNonCollidingName(m_dest);
                break;
            case OverwritePolicy::Overwrite:
                break; // QFile::WriteOnly below truncates the existing file
            case OverwritePolicy::OverwriteIfNewer:
                if (QFileInfo(m_dest).lastModified().secsTo(QFileInfo(m_source).lastModified()) > 2)
                    break; // source is newer: overwrite like above
                report(0, true, QString(), /*written=*/false); // same age or older: leave it, like Skip
                return;
            }
        }

        QDir().mkpath(QFileInfo(m_dest).absolutePath());
#ifdef Q_OS_WIN
        if (copyNative())
            return; // handled (copied, failed or cancelled); false = fall back to the portable loop
#endif
        copyChunked();
    }

private:
    // 4 MiB: fewer read/write calls than 1 MiB, which matters most on USB flash and external disks.
    static constexpr qint64 kChunkSize = 4 * 1024 * 1024;

    void copyChunked() {
        QFile source(m_source);
        QFile dest(m_dest);
        if (!source.open(QIODevice::ReadOnly)) {
            report(0, false, filesystem::explainFileFailure(m_source, filesystem::FileAccess::Read, QStringLiteral("No se pudo abrir el archivo de origen")));
            return;
        }
        if (!dest.open(QIODevice::WriteOnly)) {
            report(0, false, filesystem::explainFileFailure(m_dest, filesystem::FileAccess::Write, QStringLiteral("No se pudo crear el archivo de destino")));
            return;
        }

        m_inFlightTotalBytes->fetch_add(m_sizeBytes, std::memory_order_relaxed);
        qint64 written = 0;
        QElapsedTimer chunkReportTimer;
        chunkReportTimer.start();

        // One buffer per file, reused for every chunk: no allocation per read.
        QByteArray buffer(kChunkSize, Qt::Uninitialized);
        while (!source.atEnd()) {
            if (m_cancelled->load(std::memory_order_relaxed)) {
                dest.close();
                dest.remove(); // don't leave a truncated partial file behind
                m_inFlightTotalBytes->fetch_sub(m_sizeBytes, std::memory_order_relaxed);
                m_inFlightBytesCopied->fetch_sub(written, std::memory_order_relaxed);
                report(0, false, QStringLiteral("Cancelado"));
                return;
            }
            // Blocks this worker thread only -- the file stays open with its position
            // untouched, so resuming just continues the read/write loop where it left
            // off. Still re-checks cancel every 100ms so pausing can never make a
            // transfer un-cancellable.
            while (m_paused->load(std::memory_order_relaxed) && !m_cancelled->load(std::memory_order_relaxed))
                QThread::msleep(100);

            const qint64 readBytes = source.read(buffer.data(), kChunkSize);
            if (readBytes <= 0 && source.error() != QFile::NoError) {
                m_inFlightTotalBytes->fetch_sub(m_sizeBytes, std::memory_order_relaxed);
                m_inFlightBytesCopied->fetch_sub(written, std::memory_order_relaxed);
                report(0, false, filesystem::explainFileFailure(m_source, filesystem::FileAccess::Read, QStringLiteral("Error al leer el archivo de origen")));
                return;
            }
            if (readBytes <= 0)
                break;
            if (dest.write(buffer.constData(), readBytes) != readBytes) {
                m_inFlightTotalBytes->fetch_sub(m_sizeBytes, std::memory_order_relaxed);
                m_inFlightBytesCopied->fetch_sub(written, std::memory_order_relaxed);
                report(0, false, filesystem::explainFileFailure(m_dest, filesystem::FileAccess::Write, QStringLiteral("Error al escribir el archivo de destino (¿disco lleno?)")));
                return;
            }

            written += readBytes;
            m_inFlightBytesCopied->fetch_add(readBytes, std::memory_order_relaxed);
            m_rateLimiter->throttle(readBytes);

            if (chunkReportTimer.elapsed() >= 100) {
                chunkReportTimer.restart();
                QMetaObject::invokeMethod(
                    m_job, [job = m_job]() { job->handleChunkProgress(); }, Qt::QueuedConnection);
            }
        }

        m_inFlightTotalBytes->fetch_sub(m_sizeBytes, std::memory_order_relaxed);
        m_inFlightBytesCopied->fetch_sub(written, std::memory_order_relaxed);
        source.close();
        dest.close();
        finishMoveAndReport();
    }

#ifdef Q_OS_WIN
    /// State shared with the CopyFileExW progress callback (which runs on this same worker thread).
    struct NativeContext {
        CopyFileRunnable* self = nullptr;
        qint64 last = 0; // cumulative bytes already accounted for
        QElapsedTimer reportTimer;
    };

    static DWORD CALLBACK nativeProgress(LARGE_INTEGER /*totalSize*/, LARGE_INTEGER totalTransferred,
                                         LARGE_INTEGER /*streamSize*/, LARGE_INTEGER /*streamTransferred*/,
                                         DWORD /*streamNumber*/, DWORD /*reason*/, HANDLE /*src*/, HANDLE /*dst*/,
                                         LPVOID data) {
        auto* ctx = static_cast<NativeContext*>(data);
        CopyFileRunnable* self = ctx->self;
        if (self->m_cancelled->load(std::memory_order_relaxed))
            return PROGRESS_CANCEL;
        // Pausing blocks this worker only; cancel is still checked so a pause can't trap the transfer.
        while (self->m_paused->load(std::memory_order_relaxed) && !self->m_cancelled->load(std::memory_order_relaxed))
            Sleep(100);
        if (self->m_cancelled->load(std::memory_order_relaxed))
            return PROGRESS_CANCEL;

        const qint64 total = totalTransferred.QuadPart;
        const qint64 delta = total - ctx->last;
        if (delta > 0) {
            ctx->last = total;
            self->m_inFlightBytesCopied->fetch_add(delta, std::memory_order_relaxed);
            self->m_rateLimiter->throttle(delta);
        }
        if (ctx->reportTimer.elapsed() >= 100) {
            ctx->reportTimer.restart();
            CopyJob* job = self->m_job;
            QMetaObject::invokeMethod(job, [job]() { job->handleChunkProgress(); }, Qt::QueuedConnection);
        }
        return PROGRESS_CONTINUE;
    }

    /// Copies with the system's own CopyFileExW (faster than a hand-written loop: it keeps
    /// timestamps/attributes and uses the OS's tuned I/O path). Returns true when the file was
    /// handled (success, failure or cancel -- already reported) and false when the caller should
    /// fall back to copyChunked() (very long paths, or the OS says the operation is unsupported).
    bool copyNative() {
        const std::wstring src = QDir::toNativeSeparators(m_source).toStdWString();
        const std::wstring dst = QDir::toNativeSeparators(m_dest).toStdWString();
        if (src.size() >= 240 || dst.size() >= 240)
            return false; // beyond MAX_PATH: Qt's file layer handles these paths

        NativeContext ctx;
        ctx.self = this;
        ctx.reportTimer.start();
        m_inFlightTotalBytes->fetch_add(m_sizeBytes, std::memory_order_relaxed);

        // The destination only pre-exists for the overwrite policies; Rename/Skip never overwrite.
        DWORD flags = COPY_FILE_ALLOW_DECRYPTED_DESTINATION;
        if (m_overwrite == OverwritePolicy::Rename || m_overwrite == OverwritePolicy::Skip)
            flags |= COPY_FILE_FAIL_IF_EXISTS;

        BOOL cancelFlag = FALSE;
        const BOOL ok = CopyFileExW(src.c_str(), dst.c_str(), &nativeProgress, &ctx, &cancelFlag, flags);
        const DWORD error = ok ? 0 : GetLastError();

        m_inFlightTotalBytes->fetch_sub(m_sizeBytes, std::memory_order_relaxed);
        m_inFlightBytesCopied->fetch_sub(ctx.last, std::memory_order_relaxed);

        if (!ok) {
            if (error == ERROR_REQUEST_ABORTED || m_cancelled->load(std::memory_order_relaxed)) {
                QFile::remove(m_dest); // don't leave a truncated partial file behind
                report(0, false, QStringLiteral("Cancelado"));
                return true;
            }
            if (error == ERROR_NOT_SUPPORTED)
                return false;
            if (error == ERROR_DISK_FULL || error == ERROR_HANDLE_DISK_FULL) {
                report(0, false, filesystem::explainFileFailure(m_dest, filesystem::FileAccess::Write, QStringLiteral("Error al escribir el archivo de destino (¿disco lleno?)")));
                return true;
            }
            // Tell a source-side problem from a destination-side one the same way the portable loop does.
            if (!QFile(m_source).open(QIODevice::ReadOnly))
                report(0, false, filesystem::explainFileFailure(m_source, filesystem::FileAccess::Read, QStringLiteral("No se pudo abrir el archivo de origen")));
            else
                report(0, false, filesystem::explainFileFailure(m_dest, filesystem::FileAccess::Write, QStringLiteral("No se pudo crear el archivo de destino")));
            return true;
        }
        finishMoveAndReport();
        return true;
    }
#endif

    /// Shared tail of every successful copy: for a move, removes the source, then reports.
    void finishMoveAndReport() {
        if (m_move && !QFile::remove(m_source)) {
            // The copy itself succeeded, so the data is safe either way, but reporting
            // this as a failure (rather than silently swallowing it) is what keeps
            // CopyJob::finalize() from then treating the move as "fully clean" and
            // recursively deleting the source tree -- see the moveAfterCopy comment.
            {
                const QString reason = filesystem::explainFileFailure(m_source, filesystem::FileAccess::Delete, QString());
                report(0, false, QStringLiteral("Copiado, pero no se pudo borrar el origen") + (reason.isEmpty() ? QString() : QStringLiteral(": ") + reason));
            }
            return;
        }
        report(m_sizeBytes, true, QString());
    }

    void report(qint64 bytes, bool ok, const QString& message, bool written = true) {
        CopyJob* job = m_job;
        QString source = m_source;
        // The *actual* dest -- may differ from the ctor's if renamed on conflict. Empty
        // when nothing was written (Skip), so it's never mistaken for a real completion.
        QString dest = written ? m_dest : QString();
        // Volume that is "done" for the overall bar: a skipped file counts too (it needs no copying),
        // otherwise the percentage would stall below 100 % on any copy with a skipped conflict.
        const qint64 processed = ok ? m_sizeBytes : 0;
        QMetaObject::invokeMethod(
            job,
            [job, bytes, processed, ok, source, dest, message]() {
                job->handleFileCompleted(bytes, processed, ok, source, dest, message);
            },
            Qt::QueuedConnection);
    }

    CopyJob* m_job;
    QString m_source;
    QString m_dest;
    qint64 m_sizeBytes;
    OverwritePolicy m_overwrite;
    bool m_move;
    std::shared_ptr<std::atomic<bool>> m_cancelled;
    std::shared_ptr<std::atomic<bool>> m_paused;
    std::shared_ptr<RateLimiter> m_rateLimiter;
    std::shared_ptr<std::atomic<qint64>> m_inFlightTotalBytes;
    std::shared_ptr<std::atomic<qint64>> m_inFlightBytesCopied;
};

} // namespace

CopyJob::CopyJob(QVector<QString> sourcePaths, QString destinationDir, CopyOptions options, QObject* parent)
    : QObject(parent)
    , m_sourcePaths(std::move(sourcePaths))
    , m_destinationDir(std::move(destinationDir))
    , m_options(options)
    , m_cancelled(std::make_shared<std::atomic<bool>>(false))
    , m_paused(std::make_shared<std::atomic<bool>>(false)) {
    // Many simultaneous writers make USB flash drives and external disks slower overall (the
    // controller keeps switching between files), so removable destinations get at most 2 workers.
    const int parallelism = isRemovableDrive(m_destinationDir)
        ? qMin(2, m_options.maxDegreeOfParallelism)
        : m_options.maxDegreeOfParallelism;
    m_pool.setMaxThreadCount(qMax(1, parallelism));
}

void CopyJob::cancel() {
    m_cancelled->store(true, std::memory_order_relaxed);
}

void CopyJob::pause() {
    m_paused->store(true, std::memory_order_relaxed);
}

void CopyJob::resume() {
    m_paused->store(false, std::memory_order_relaxed);
}

void CopyJob::enumerate() {
    QDir().mkpath(m_destinationDir);

    for (const QString& rawPath : m_sourcePaths) {
        const QFileInfo info(rawPath);
        const QString sourcePath = info.absoluteFilePath();

        if (info.isDir() && !filesystem::isSymlinkOrJunction(sourcePath)) {
            const QString topName = info.fileName();

            // Depth-first walk; never descend into a symlink/junction (matches
            // filesystem::DirectoryListing's traversal policy -- avoids infinite loops
            // and copying outside the tree the user actually selected).
            QStack<QPair<QString, QString>> pending; // (absoluteDir, relativeDir)
            pending.push({ sourcePath, topName });

            while (!pending.isEmpty()) {
                const auto [absDir, relDir] = pending.pop();
                QDir dir(absDir);
                const auto entries = dir.entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot);
                for (const QFileInfo& entry : entries) {
                    const QString relPath = relDir + QLatin1Char('/') + entry.fileName();
                    if (entry.isDir()) {
                        if (!filesystem::isSymlinkOrJunction(entry.absoluteFilePath()))
                            pending.push({ entry.absoluteFilePath(), relPath });
                    } else {
                        m_files.push_back({ entry.absoluteFilePath(),
                                             QDir(m_destinationDir).filePath(relPath),
                                             entry.size() });
                        m_totalBytes += entry.size();
                    }
                }
            }
        } else if (info.isFile()) {
            m_files.push_back({ sourcePath, QDir(m_destinationDir).filePath(info.fileName()), info.size() });
            m_totalBytes += info.size();
        }
        // Anything else (vanished/inaccessible path) is silently skipped, same as
        // RayoCopy.Core's behaviour: nothing meaningful to report per-item here.
    }
}

void CopyJob::start() {
    enumerate();
    m_progressTimer.start();

    if (m_files.isEmpty()) {
        finalize();
        return;
    }

    // Refuse up front -- before a single byte is written -- when the destination clearly can't hold
    // the result, instead of failing halfway through and leaving a partial copy behind. Only bytes
    // that would really be added count: a file skipped by the policy costs nothing, an overwritten
    // one costs only its growth.
    {
        qint64 needed = 0;
        for (const FileEntry& file : m_files) {
            const QFileInfo existing(file.destPath);
            if (!existing.exists()) {
                needed += file.sizeBytes;
            } else if (m_options.overwrite == OverwritePolicy::Rename) {
                needed += file.sizeBytes;
            } else if (m_options.overwrite != OverwritePolicy::Skip) {
                needed += qMax<qint64>(0, file.sizeBytes - existing.size());
            }
        }
        QDir().mkpath(m_destinationDir);
        const qint64 available = m_options.availableBytesOverride ? *m_options.availableBytesOverride
                                                                  : QStorageInfo(m_destinationDir).bytesAvailable();
        if (needed > 0 && available >= 0 && needed > available) {
            const QString message =
                QStringLiteral("Espacio insuficiente en el destino: se necesitan %1 y hay %2 libres. No se copió nada.")
                    .arg(QLocale().formattedDataSize(needed), QLocale().formattedDataSize(available));
            {
                QMutexLocker locker(&m_errorsMutex);
                m_errors.push_back({ m_destinationDir, message });
            }
            emit fileFailed({ m_destinationDir, message });
            finalize();
            return;
        }
    }

    for (const FileEntry& file : m_files) {
        auto* runnable = new CopyFileRunnable(this, file.sourcePath, file.destPath, file.sizeBytes,
                                               m_options.overwrite, m_options.moveAfterCopy, m_cancelled, m_paused,
                                               m_rateLimiter, m_inFlightTotalBytes, m_inFlightBytesCopied);
        m_pool.start(runnable);
    }
}

void CopyJob::handleFileCompleted(qint64 bytesCopied, qint64 bytesProcessed, bool ok, const QString& path,
                                   const QString& dest, const QString& message) {
    m_lastCompletedFile = path; // only ever touched here, which always runs on this object's own thread
    m_bytesProcessed.fetch_add(bytesProcessed, std::memory_order_relaxed);
    if (ok) {
        m_filesCopied.fetch_add(1, std::memory_order_relaxed);
        m_bytesCopied.fetch_add(bytesCopied, std::memory_order_relaxed);
        if (!dest.isEmpty()) // empty means nothing was actually written (Skip policy)
            m_completedPairs.push_back({ path, dest });
    } else {
        QMutexLocker locker(&m_errorsMutex);
        m_errors.push_back({ path, message });
        locker.unlock();
        emit fileFailed({ path, message });
    }

    const qint64 completed = m_filesCompleted.fetch_add(1, std::memory_order_relaxed) + 1;
    emitProgress(completed == m_files.size());

    if (completed == m_files.size())
        finalize();
}

void CopyJob::handleChunkProgress() {
    emitProgress(false);
}

void CopyJob::emitProgress(bool force) {
    if (!force && m_progressTimer.elapsed() < 100)
        return;
    m_progressTimer.restart();

    CopyProgress progress;
    progress.totalFiles = m_files.size();
    progress.filesCopied = m_filesCompleted.load(std::memory_order_relaxed);
    progress.totalBytes = m_totalBytes;
    progress.bytesCopied = m_bytesCopied.load(std::memory_order_relaxed);
    progress.bytesProcessed = m_bytesProcessed.load(std::memory_order_relaxed);
    progress.currentFileTotalBytes = m_inFlightTotalBytes->load(std::memory_order_relaxed);
    progress.currentFileBytesCopied = m_inFlightBytesCopied->load(std::memory_order_relaxed);
    progress.currentFile = m_lastCompletedFile;
    emit progressChanged(progress);
}

void CopyJob::finalize() {
    CopyResult result;
    result.totalFiles = m_files.size();
    result.filesCopied = m_filesCopied.load(std::memory_order_relaxed);
    result.totalBytes = m_totalBytes;
    result.bytesCopied = m_bytesCopied.load(std::memory_order_relaxed);
    result.wasCancelled = m_cancelled->load(std::memory_order_relaxed);

    QMutexLocker locker(&m_errorsMutex);
    result.errors = m_errors;
    locker.unlock();

    result.completedPairs = m_completedPairs;

    // Every individual file's source was already removed by CopyFileRunnable as it
    // succeeded; this just sweeps the now-empty directory trees left behind by a move.
    // removeEmptyDirsRecursively() only ever rmdir()s an empty directory, so a
    // Skip-policy conflict (whose source file is deliberately left in place) safely
    // keeps its containing directory too -- no need to gate this on zero errors.
    if (m_options.moveAfterCopy && !result.wasCancelled) {
        for (const QString& rawPath : m_sourcePaths) {
            const QFileInfo info(rawPath);
            if (info.isDir() && !filesystem::isSymlinkOrJunction(info.absoluteFilePath()))
                removeEmptyDirsRecursively(info.absoluteFilePath());
        }
    }

    emit finished(result);
}

} // namespace rc::operations
