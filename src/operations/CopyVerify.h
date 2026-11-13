// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QPair>
#include <QString>
#include <QStringList>
#include <QVector>

#include <atomic>
#include <functional>

namespace rc::operations {

struct VerifyResult {
    qint64 checked = 0;      ///< pairs compared
    QStringList different;   ///< destinations whose content is not identical to the source
    QStringList unreadable;  ///< pairs where one side could not be opened
    bool cancelled = false;
    bool allGood() const { return !cancelled && different.isEmpty() && unreadable.isEmpty(); }
};

/// Compares each (source, destination) pair byte by byte (1 MiB at a time, stopping at the first
/// difference). Used after a copy to prove the destination really holds the same data.
/// `progress(done, total)` is called after each pair.
VerifyResult verifyCopies(const QVector<QPair<QString, QString>>& pairs, const std::atomic<bool>& cancel,
                          const std::function<void(qint64 done, qint64 total)>& progress = {});

} // namespace rc::operations
