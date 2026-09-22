// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "filesystem/DirectoryEntry.h"

#include <QString>
#include <QVector>

namespace rc::filesystem {

/// Enumerates one directory's immediate children. Synchronous for the vertical slice
/// (streamed/background enumeration for very large directories is deferred -- see the
/// project plan's explicit note on this scope cut).
class DirectoryListing {
public:
    /// Re-reads `path` from disk. Returns false (and leaves entries() untouched) if the
    /// path doesn't exist or can't be read, so callers can show an error instead of
    /// silently clearing the panel.
    bool reload(const QString& path);

    const QString& path() const { return m_path; }
    const QVector<DirectoryEntry>& entries() const { return m_entries; }

private:
    QString m_path;
    QVector<DirectoryEntry> m_entries;
};

} // namespace rc::filesystem
