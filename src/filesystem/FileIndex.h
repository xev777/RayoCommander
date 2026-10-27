// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "filesystem/FileSearchEngine.h"

#include <QByteArray>
#include <QDateTime>
#include <QObject>
#include <QStringList>
#include <QVector>

#include <atomic>
#include <functional>
#include <memory>
#include <mutex>

class QThread;
class QTimer;

namespace rc::filesystem {

/// "Instant search": an in-memory index of every file and folder name under a set of roots, so a
/// name search is a scan over RAM (about a tenth of a second for ~2 million entries) instead of a live
/// walk of the disk. Built on a background thread (one FindFirstFileEx/QDirIterator pass per
/// root, never following symlinks/junctions) and saved to disk.
///
/// Honest limits: it is a snapshot, rebuilt on demand -- there is no change journal, so files
/// created after the last build don't show up until the next rebuild (hits that were deleted since
/// are filtered out when results are materialized). That is the trade made to stay portable and
/// not need administrator rights (NTFS-journal indexing does).
///
/// Memory: it is only loaded when the search is first used and is dropped again after a couple of
/// minutes without use (reloading from disk takes a second or two). While loaded it costs ~15 bytes
/// per entry plus the names themselves (UTF-8, one buffer, no per-string overhead).
class FileIndex : public QObject {
    Q_OBJECT
public:
    explicit FileIndex(QString persistPath, QObject* parent = nullptr);
    ~FileIndex() override;

    /// Loads a previously saved index (if any) on a background thread; emits `ready()`.
    void loadFromDisk();
    /// Makes the index usable: nothing to do if it already is (or is being built/loaded); otherwise loads
    /// the saved snapshot, or -- when there is none, or it could not be loaded -- builds a new one over
    /// `roots`.
    void ensureAvailable(const QStringList& roots);
    /// (Re)builds from scratch over `roots`; a build already running is cancelled first.
    void rebuild(const QStringList& roots);
    void cancelBuild();

    /// Tells the index it is in use: postpones the automatic unload (see above).
    void touch();
    /// Drops the in-memory data (the saved snapshot on disk stays). Safe while a search is running: that
    /// search keeps its own reference until it finishes.
    void unload();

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
    void ready(); // a build or load finished and the index is queryable (or failed: check hasData())

public:
    /// Compact layout: every entry name sits in one UTF-8 buffer (each followed by '\n') -- no per-string
    /// object overhead, half the size of UTF-16 -- searched in place with an ASCII-case-folding scan; folders
    /// are stored once as (parent, name) and entries just point at theirs, so a path is rebuilt on demand
    /// instead of being kept as a string per file.
    struct Data {
        QByteArray names;        // UTF-8 names, each terminated by '\n'
        QVector<int> offsets;    // start of each entry's name inside `names`
        QVector<int> dirIndex;   // which directory holds each entry
        QByteArray dirNames;     // UTF-8 own name of each directory, '\n'-terminated (roots: the full root path)
        QVector<int> dirNameOffset;
        QVector<int> dirParent;  // parent directory, -1 for a root
        QStringList roots;
        QDateTime builtAt;

        QString dirPath(int dir) const;   // "C:/Users/x/" (trailing slash)
        QString pathOf(int entry) const;
        QString nameOf(int entry) const;
    };
    /// True when every offset/index in `d` is in range and folders form a proper tree. Checked on every
    /// load: the file lives in a user-writable folder, and a corrupt or tampered one must not crash us.
    static bool isConsistent(const Data& d);

private:
    void startThread(std::function<void()> work);
    void joinThread();

    QString m_persistPath;
    mutable std::mutex m_mutex;
    std::shared_ptr<const Data> m_data;
    std::unique_ptr<QThread> m_thread;
    QTimer* m_idleTimer = nullptr;
    std::atomic<bool> m_cancel{ false };
    std::atomic<bool> m_building{ false };
    std::atomic<bool> m_loadFailed{ false };
};

} // namespace rc::filesystem
