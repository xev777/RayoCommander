// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "filesystem/FileSearchEngine.h"

#include <QDateTime>
#include <QObject>
#include <QStringList>
#include <QVector>

#include <atomic>
#include <functional>
#include <memory>
#include <mutex>

class QThread;

namespace rc::filesystem {

/// "Instant search": an in-memory index of every file and folder name under a set of roots, so a
/// name search is a scan over RAM (tens of milliseconds for a million entries) instead of a live
/// walk of the disk. Built on a background thread (one FindFirstFileEx/QDirIterator pass per
/// root, never following symlinks/junctions), saved to disk, and reloaded at the next start.
///
/// Honest limits: it is a snapshot, rebuilt on demand -- there is no change journal, so files
/// created after the last build don't show up until the next rebuild (hits that were deleted since
/// are filtered out when results are materialized). That is the trade made to stay portable and
/// not need administrator rights (NTFS-journal indexing does).
class FileIndex : public QObject {
    Q_OBJECT
public:
    explicit FileIndex(QString persistPath, QObject* parent = nullptr);
    ~FileIndex() override;

    /// Loads a previously saved index (if any) on a background thread; emits `ready()`.
    void loadFromDisk();
    /// Makes the index usable: nothing to do if it already is (or is being built); otherwise loads the
    /// saved snapshot, or -- when there is none, or it could not be loaded -- builds a new one over `roots`.
    /// Called lazily when the instant search is first used, so the ~400 MB index is not held in memory
    /// (nor read from disk at startup) by anyone who never uses it.
    void ensureAvailable(const QStringList& roots);
    /// (Re)builds from scratch over `roots`; a build already running is cancelled first.
    void rebuild(const QStringList& roots);
    void cancelBuild();

    bool isBuilding() const { return m_building.load(); }
    bool hasData() const;
    qint64 entryCount() const;
    QDateTime builtAt() const;
    QStringList roots() const;

    /// Entries whose *name* matches `pattern`: a plain word is a case-insensitive substring match;
    /// wildcards (`*`, `?`) and several patterns separated by `;` work like the normal search.
    /// Entries that no longer exist are dropped. At most `maxResults` results.
    QVector<SearchResult> search(const QString& pattern, int maxResults = 2000) const;

    /// The drives worth indexing by default: local fixed disks.
    static QStringList defaultRoots();

signals:
    void buildProgress(qint64 entriesSoFar);
    void ready(); // a build or load finished and the index is queryable

public:
    /// Compact layout (a million-plus entries must fit in a few hundred MB, and be scannable in
    /// tens of ms): every name sits in one big string, each followed by '\n'; a lowercase twin of
    /// that string is what gets searched (plain case-sensitive indexOf is far faster than
    /// per-character case folding); folders are stored once and entries just point at theirs.
    struct Data {
        QString names;           // original-case names, each terminated by '\n'
        QString lowerNames;      // same length, lowercased per UTF-16 unit
        QVector<int> offsets;    // start of each entry's name inside `names`
        QVector<int> dirIndex;   // which of `dirs` holds each entry
        QStringList dirs;        // directory paths, each ending in '/'
        QStringList roots;
        QDateTime builtAt;
        void finishLower();
        QString pathOf(int entry) const;
    };

private:
    void startThread(std::function<void()> work);
    void joinThread();

    QString m_persistPath;
    mutable std::mutex m_mutex;
    std::shared_ptr<const Data> m_data;
    std::unique_ptr<QThread> m_thread;
    std::atomic<bool> m_cancel{ false };
    std::atomic<bool> m_building{ false };
    std::atomic<bool> m_loadFailed{ false };
};

} // namespace rc::filesystem
