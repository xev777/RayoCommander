// SPDX-License-Identifier: GPL-3.0-or-later
#include "filesystem/FileSearchEngine.h"
#include "filesystem/PathUtils.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QThread>

#include <functional>

namespace rc::filesystem {

namespace {
constexpr qint64 kMaxContentSearchBytes = 25 * 1024 * 1024; // skip anything bigger, for speed
constexpr int kBatchSize = 50;
constexpr int kMaxResults = 5000;

bool looksBinary(const QByteArray& sample) {
    return sample.contains('\0');
}

bool fileContainsText(const QString& path, const QString& needleLower) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    if (file.size() > kMaxContentSearchBytes)
        return false;

    const QByteArray data = file.readAll();
    if (looksBinary(data.left(8192)))
        return false;

    // ASCII/Latin-1 case-insensitive byte search: covers the overwhelming common case
    // (source code, configs, logs) without the complexity of full Unicode case folding.
    return data.toLower().contains(needleLower.toUtf8());
}
} // namespace

FileSearchEngine::FileSearchEngine(SearchOptions options, QObject* parent)
    : QObject(parent), m_options(std::move(options)), m_cancelled(std::make_shared<std::atomic<bool>>(false)) {
    qRegisterMetaType<rc::filesystem::SearchResult>();
    qRegisterMetaType<QVector<rc::filesystem::SearchResult>>();
}

FileSearchEngine::~FileSearchEngine() {
    if (m_thread) {
        cancel();
        m_thread->wait();
    }
}

void FileSearchEngine::start() {
    m_thread.reset(QThread::create([this]() { run(); }));
    m_thread->start();
}

void FileSearchEngine::cancel() {
    m_cancelled->store(true);
}

void FileSearchEngine::run() {
    QStringList filters;
    for (const QString& part : m_options.namePattern.split(QLatin1Char(';'), Qt::SkipEmptyParts))
        filters << part.trimmed();
    if (filters.isEmpty())
        filters << QStringLiteral("*");

    const QString needleLower = m_options.contentText.trimmed().toLower();
    const bool contentSearch = !needleLower.isEmpty();

    QVector<SearchResult> batch;
    int total = 0;
    QString lastReportedDir;
    qint64 lastProgressMs = 0;

    auto flushBatch = [this, &batch]() {
        if (batch.isEmpty())
            return;
        const QVector<SearchResult> copy = batch;
        QMetaObject::invokeMethod(
            this, [this, copy]() { emit resultsFound(copy); }, Qt::QueuedConnection);
        batch.clear();
    };

    // Manual recursive walk rather than QDirIterator::Subdirectories: the latter follows
    // symlinked/junction directories with no cycle detection, so a folder symlinked to one
    // of its own ancestors (or two folders symlinked to each other) would recurse forever
    // -- exactly the failure mode DirectoryScanner/DiskUsageScanner/CopyJob/ZipOperations
    // all already guard against via isSymlinkOrJunction(). A symlinked *file* is still
    // matched normally; only descending into a symlinked *directory* is skipped.
    std::function<void(const QString&)> walk = [&](const QString& dirPath) {
        if (m_cancelled->load() || total >= kMaxResults)
            return;

        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        if (dirPath != lastReportedDir && now - lastProgressMs >= 150) {
            lastProgressMs = now;
            lastReportedDir = dirPath;
            QMetaObject::invokeMethod(
                this, [this, dirPath]() { emit scanning(dirPath); }, Qt::QueuedConnection);
        }

        const QDir dir(dirPath);
        const auto infos =
            dir.entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System, QDir::NoSort);
        QStringList subdirs;
        for (const QFileInfo& info : infos) {
            if (m_cancelled->load() || total >= kMaxResults)
                return;

            const QString childPath = info.absoluteFilePath();
            if (info.isDir()) {
                if (m_options.includeSubdirectories && !isSymlinkOrJunction(childPath))
                    subdirs << childPath;
                continue;
            }

            if (!QDir::match(filters, info.fileName()))
                continue;
            if (contentSearch && !fileContainsText(childPath, needleLower))
                continue;

            SearchResult result;
            result.path = childPath;
            result.sizeBytes = info.size();
            result.modified = info.lastModified();
            batch.push_back(result);
            ++total;

            if (batch.size() >= kBatchSize)
                flushBatch();
        }

        for (const QString& subdir : subdirs) {
            if (m_cancelled->load() || total >= kMaxResults)
                return;
            walk(subdir);
        }
    };

    // "Todo el equipo" walks one drive after another (not in parallel -- see the comment
    // on SearchOptions::startDirectories) but shares the same batch/cap/progress-throttle
    // state across all of them, so the result cap and result streaming behave exactly the
    // same as a single-folder search.
    for (const QString& root : m_options.startDirectories) {
        if (m_cancelled->load() || total >= kMaxResults)
            break;
        walk(root);
    }
    flushBatch();

    const bool cancelled = m_cancelled->load();
    QMetaObject::invokeMethod(
        this, [this, total, cancelled]() { emit finished(total, cancelled); }, Qt::QueuedConnection);
}

} // namespace rc::filesystem
