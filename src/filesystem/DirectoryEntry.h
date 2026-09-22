// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDateTime>
#include <QString>

namespace rc::filesystem {

/// Plain data snapshot of one filesystem entry. No Qt::Widgets dependency, no behavior --
/// this is what makes DirectoryListing testable with Catch2 alone.
struct DirectoryEntry {
    QString name;
    qint64 sizeBytes = 0;
    QDateTime modified;
    bool isDir = false;
    bool isSymlinkOrJunction = false;
};

} // namespace rc::filesystem
