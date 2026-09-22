// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QThread>
#include <algorithm>

namespace rc::operations {

/// v1 has exactly one conflict policy: skip files that already exist at the
/// destination. Full skip/overwrite/rename/overwrite-all/cancel policies are a later
/// phase (spec section 9) -- this is the "basic conflict handling is enough for the
/// vertical slice" scope cut called out in the project plan.
enum class OverwritePolicy { Skip };

struct CopyOptions {
    /// Small-file copy throughput is bound by per-file latency (open/create/close, AV
    /// scan, network round trip), not disk bandwidth -- same reasoning as RayoCopy.Core,
    /// so this is deliberately much higher than the core count.
    int maxDegreeOfParallelism = std::min(QThread::idealThreadCount() * 8, 64);
    OverwritePolicy overwrite = OverwritePolicy::Skip;
};

} // namespace rc::operations
