// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDateTime>
#include <QMutex>
#include <QMutexLocker>
#include <QThread>
#include <atomic>

namespace rc::operations {

/// Shared, thread-safe throughput cap for a CopyJob's speed-limit setting -- one instance
/// per job, called from every CopyFileRunnable worker thread after each chunk write.
/// Deliberately a single shared per-job budget (not per-file): with several files copying
/// in parallel, the *job's* total rate is what "X MB/s" means to the user, not each file
/// individually racing to that same cap.
class RateLimiter {
public:
    /// 0 (the default) means unlimited -- safe to call live, from the UI thread, while
    /// workers are actively throttling against it.
    void setLimitBytesPerSecond(qint64 limit) { m_limitBytesPerSec.store(limit, std::memory_order_relaxed); }
    qint64 limitBytesPerSecond() const { return m_limitBytesPerSec.load(std::memory_order_relaxed); }

    /// Call right after writing `bytesJustWritten`. Sleeps the calling (worker) thread
    /// just long enough to keep the job's aggregate throughput under the configured cap;
    /// a no-op whenever the limit is 0.
    void throttle(qint64 bytesJustWritten) {
        const qint64 limit = m_limitBytesPerSec.load(std::memory_order_relaxed);
        if (limit <= 0)
            return;

        QMutexLocker locker(&m_mutex);
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        if (now - m_windowStartMs >= 1000) {
            m_windowStartMs = now;
            m_bytesThisWindow = 0;
        }
        m_bytesThisWindow += bytesJustWritten;

        if (m_bytesThisWindow > limit) {
            const qint64 sleepMs = 1000 - (now - m_windowStartMs);
            if (sleepMs > 0) {
                // Unlocked while sleeping so other threads' throttle() calls (accumulating
                // into the *next* window) aren't blocked behind this one's wait.
                locker.unlock();
                QThread::msleep(sleepMs);
                locker.relock();
            }
            m_windowStartMs = QDateTime::currentMSecsSinceEpoch();
            m_bytesThisWindow = 0;
        }
    }

private:
    std::atomic<qint64> m_limitBytesPerSec{ 0 };
    QMutex m_mutex;
    qint64 m_windowStartMs = 0;
    qint64 m_bytesThisWindow = 0;
};

} // namespace rc::operations
