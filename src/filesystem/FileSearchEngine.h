// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDateTime>
#include <QObject>
#include <QString>
#include <QVector>
#include <atomic>
#include <memory>

class QThread;

namespace rc::filesystem {

struct SearchResult {
    QString path;
    qint64 sizeBytes = 0;
    QDateTime modified;
};

struct SearchOptions {
    /// One entry for "carpeta actual" (the active panel's directory), one per ready
    /// volume for "todo el equipo" -- see SearchDialog's scope combo. Walked one after
    /// another, not in parallel: simpler cancellation/progress accounting, and searching
    /// several drives at once would just contend with itself for disk I/O anyway.
    QStringList startDirectories;
    QString namePattern = QStringLiteral("*"); // wildcard(s), e.g. "*.txt;*.log"
    QString contentText; // empty = filename-only search
    bool includeSubdirectories = true;
};

/// Background (own-thread) recursive file search, built specifically to not have the
/// problem the user is trying to get away from: Windows Search either relies on a
/// (sometimes stale/incomplete) index or falls back to a slow, UI-blocking walk. This
/// always does a live walk of the real filesystem -- so results are never stale -- but
/// off the UI thread and streamed back in batches as they're found, instead of freezing
/// the window until the entire tree has been walked.
class FileSearchEngine : public QObject {
    Q_OBJECT
public:
    explicit FileSearchEngine(SearchOptions options, QObject* parent = nullptr);
    ~FileSearchEngine() override;

    void start();
    void cancel();

signals:
    /// Batched (not one signal per match) so a search that matches thousands of files
    /// doesn't flood the UI thread's event queue.
    void resultsFound(QVector<rc::filesystem::SearchResult> batch);
    /// Throttled "still alive" feedback -- which folder it's currently walking.
    void scanning(const QString& currentDirectory);
    void finished(int totalMatches, bool wasCancelled);

private:
    void run();

    SearchOptions m_options;
    std::unique_ptr<QThread> m_thread;
    std::shared_ptr<std::atomic<bool>> m_cancelled;
};

} // namespace rc::filesystem

Q_DECLARE_METATYPE(rc::filesystem::SearchResult)
Q_DECLARE_METATYPE(QVector<rc::filesystem::SearchResult>)
