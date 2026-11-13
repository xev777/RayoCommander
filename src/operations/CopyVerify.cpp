// SPDX-License-Identifier: GPL-3.0-or-later
#include "operations/CopyVerify.h"

#include <QFile>

namespace rc::operations {

namespace {

enum class Same { Yes, No, Unreadable };

Same sameContent(const QString& a, const QString& b) {
    QFile fa(a);
    QFile fb(b);
    if (!fa.open(QIODevice::ReadOnly) || !fb.open(QIODevice::ReadOnly))
        return Same::Unreadable;
    if (fa.size() != fb.size())
        return Same::No;
    constexpr qint64 kChunk = 1024 * 1024;
    while (!fa.atEnd()) {
        const QByteArray x = fa.read(kChunk);
        const QByteArray y = fb.read(kChunk);
        if (x.size() != y.size())
            return Same::No;
        if (x.isEmpty())
            break;
        if (x != y)
            return Same::No;
    }
    return Same::Yes;
}

} // namespace

VerifyResult verifyCopies(const QVector<QPair<QString, QString>>& pairs, const std::atomic<bool>& cancel,
                          const std::function<void(qint64, qint64)>& progress) {
    VerifyResult result;
    qint64 done = 0;
    for (const auto& pair : pairs) {
        if (cancel.load(std::memory_order_relaxed)) {
            result.cancelled = true;
            break;
        }
        switch (sameContent(pair.first, pair.second)) {
        case Same::Yes:
            break;
        case Same::No:
            result.different.append(pair.second);
            break;
        case Same::Unreadable:
            result.unreadable.append(pair.second);
            break;
        }
        ++result.checked;
        if (progress)
            progress(++done, pairs.size());
    }
    return result;
}

} // namespace rc::operations
