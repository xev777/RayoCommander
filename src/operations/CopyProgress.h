// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QMetaType>
#include <QPair>
#include <QString>
#include <QVector>

namespace rc::operations {

struct CopyProgress {
    qint64 totalFiles = 0;
    qint64 filesCopied = 0;
    qint64 totalBytes = 0;
    qint64 bytesCopied = 0;
    /// Bytes of the files already finished, copied or skipped: the basis of the overall percentage
    /// (volume, not file count, so a few huge files and many tiny ones read correctly).
    qint64 bytesProcessed = 0;
    QString currentFile;

    /// Progress within the file(s) presently being copied (chunked read/write), for a
    /// "current file" bar alongside the overall one -- matches Norton Commander's
    /// classic dual-bar copy dialog. With parallel workers, several files are "current"
    /// at once; this is the sum across in-flight files, which degrades gracefully to a
    /// single accurate bar when maxDegreeOfParallelism is 1.
    qint64 currentFileBytesCopied = 0;
    qint64 currentFileTotalBytes = 0;
};

struct CopyError {
    QString path;
    QString message;
};

struct CopyResult {
    qint64 totalFiles = 0;
    qint64 filesCopied = 0;
    qint64 totalBytes = 0;
    qint64 bytesCopied = 0;
    bool wasCancelled = false;
    QVector<CopyError> errors;

    /// (source, actual destination) for every file that was really written -- "actual"
    /// because OverwritePolicy::Rename can change the destination name at copy time
    /// (e.g. "file (2).txt"), so this is the only reliable record of where each file
    /// really ended up. Lets the caller build an undo entry without having to
    /// re-derive destination paths (and possibly get them wrong).
    QVector<QPair<QString, QString>> completedPairs;
};

} // namespace rc::operations

Q_DECLARE_METATYPE(rc::operations::CopyProgress)
Q_DECLARE_METATYPE(rc::operations::CopyError)
Q_DECLARE_METATYPE(rc::operations::CopyResult)
