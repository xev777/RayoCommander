// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QThread>
#include <algorithm>
#include <optional>

namespace rc::operations {

/// What to do when a destination file already exists. Chosen upfront (in Options, or by
/// whoever constructs CopyOptions) rather than prompted mid-copy: with many files
/// copying in parallel, a per-conflict blocking prompt would mean juggling several
/// worker threads waiting on one dialog at once, for marginal benefit over just picking
/// a policy once per operation -- the same tradeoff RayoCopy.Core (the C# sibling
/// engine) made.
enum class OverwritePolicy {
    Skip,      // leave the existing destination file untouched
    Overwrite, // replace it
    Rename,    // copy alongside it as "name (2).ext"
    OverwriteIfNewer, // replace it only when the source was modified more than 2 s after it; else skip
};

struct CopyOptions {
    /// Small-file copy throughput is bound by per-file latency (open/create/close, AV
    /// scan, network round trip), not disk bandwidth -- same reasoning as RayoCopy.Core,
    /// so this is deliberately much higher than the core count.
    int maxDegreeOfParallelism = std::min(QThread::idealThreadCount() * 8, 64);
    OverwritePolicy overwrite = OverwritePolicy::Skip;

    /// F6 Move reuses the same parallel engine as F5 Copy: each file's source is removed
    /// right after that file's own copy succeeds (never before, and never for a
    /// skipped/failed file), and CopyJob cleans up now-empty source directory trees once
    /// the whole job finishes with zero failures.
    bool moveAfterCopy = false;

    /// Test hook: pretend the destination volume has this many bytes free (normally queried with
    /// QStorageInfo). Lets the "not enough space" guard be exercised without filling a real disk.
    std::optional<qint64> availableBytesOverride;
};

} // namespace rc::operations
