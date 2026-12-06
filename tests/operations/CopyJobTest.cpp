// SPDX-License-Identifier: GPL-3.0-or-later
#include "operations/CopyJob.h"

#include <QCoreApplication>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QTemporaryDir>
#include <QTimer>

#include <catch2/catch_test_macros.hpp>

using namespace rc::operations;

namespace {

/// CopyJob reports completion via queued connections, so the test needs a running Qt
/// event loop. QCoreApplication is fine here (no widgets needed) and is safe to
/// construct/destroy per test case as long as only one exists at a time.
struct QtEventLoopFixture {
    int argc = 1;
    char argv0[8] = "rc_test";
    char* argv[1] = { argv0 };
    QCoreApplication app{ argc, argv };
};

void runUntilFinished(CopyJob& job, CopyResult& outResult) {
    QEventLoop loop;
    QObject::connect(&job, &CopyJob::finished, &loop, [&](const CopyResult& result) {
        outResult = result;
        loop.quit();
    });

    QTimer safetyTimeout;
    safetyTimeout.setSingleShot(true);
    QObject::connect(&safetyTimeout, &QTimer::timeout, &loop, &QEventLoop::quit);
    safetyTimeout.start(10000);

    job.start();
    loop.exec();
}

QByteArray readAll(const QString& path) {
    QFile f(path);
    f.open(QIODevice::ReadOnly);
    return f.readAll();
}

} // namespace

TEST_CASE("Skip policy leaves an existing conflict untouched", "[CopyJob]") {
    QtEventLoopFixture fixture;

    QTemporaryDir sourceDir;
    QTemporaryDir destDir;
    REQUIRE(sourceDir.isValid());
    REQUIRE(destDir.isValid());
    QDir source(sourceDir.path());
    QDir dest(destDir.path());

    REQUIRE(source.mkdir("subdir"));
    {
        QFile f(source.filePath("loose.txt"));
        f.open(QIODevice::WriteOnly);
        f.write("loose-content");
    }
    {
        QFile f(source.filePath("subdir/nested.txt"));
        f.open(QIODevice::WriteOnly);
        f.write("nested-content");
    }

    // Pre-existing collision: this exact destination file already exists, so the v1
    // "skip" policy must leave it untouched rather than overwrite it.
    {
        QFile f(dest.filePath("loose.txt"));
        f.open(QIODevice::WriteOnly);
        f.write("do-not-overwrite-me");
    }

    QVector<QString> sources = { source.filePath("loose.txt"), source.filePath("subdir") };
    CopyJob job(sources, destDir.path(), CopyOptions{});

    CopyResult result;
    runUntilFinished(job, result);

    REQUIRE_FALSE(result.wasCancelled);
    REQUIRE(result.totalFiles == 2);
    REQUIRE(result.errors.isEmpty());

    // The collision was skipped, not overwritten.
    REQUIRE(readAll(dest.filePath("loose.txt")) == "do-not-overwrite-me");
    // The non-conflicting nested file copied byte-for-byte.
    REQUIRE(readAll(dest.filePath("subdir/nested.txt")) == "nested-content");

    // completedPairs (what MainWindow's undo stack is built from) must record only the
    // file that was actually written -- a skipped conflict was never touched, so
    // "undoing" this copy must not try to remove the pre-existing loose.txt.
    REQUIRE(result.completedPairs.size() == 1);
    REQUIRE(result.completedPairs.first().first == source.filePath("subdir/nested.txt"));
    REQUIRE(result.completedPairs.first().second == dest.filePath("subdir/nested.txt"));
}

TEST_CASE("Overwrite policy replaces an existing conflict", "[CopyJob]") {
    QtEventLoopFixture fixture;

    QTemporaryDir sourceDir;
    QTemporaryDir destDir;
    REQUIRE(sourceDir.isValid());
    REQUIRE(destDir.isValid());
    QDir source(sourceDir.path());
    QDir dest(destDir.path());

    { QFile f(source.filePath("file.txt")); f.open(QIODevice::WriteOnly); f.write("new-content"); }
    { QFile f(dest.filePath("file.txt")); f.open(QIODevice::WriteOnly); f.write("stale-content-to-replace"); }

    CopyOptions options;
    options.overwrite = OverwritePolicy::Overwrite;
    CopyJob job({ source.filePath("file.txt") }, destDir.path(), options);

    CopyResult result;
    runUntilFinished(job, result);

    REQUIRE_FALSE(result.wasCancelled);
    REQUIRE(result.errors.isEmpty());
    REQUIRE(readAll(dest.filePath("file.txt")) == "new-content");
}

TEST_CASE("Rename policy copies alongside an existing conflict instead of replacing it", "[CopyJob]") {
    QtEventLoopFixture fixture;

    QTemporaryDir sourceDir;
    QTemporaryDir destDir;
    REQUIRE(sourceDir.isValid());
    REQUIRE(destDir.isValid());
    QDir source(sourceDir.path());
    QDir dest(destDir.path());

    { QFile f(source.filePath("file.txt")); f.open(QIODevice::WriteOnly); f.write("new-content"); }
    { QFile f(dest.filePath("file.txt")); f.open(QIODevice::WriteOnly); f.write("original-content"); }

    CopyOptions options;
    options.overwrite = OverwritePolicy::Rename;
    CopyJob job({ source.filePath("file.txt") }, destDir.path(), options);

    CopyResult result;
    runUntilFinished(job, result);

    REQUIRE_FALSE(result.wasCancelled);
    REQUIRE(result.errors.isEmpty());
    REQUIRE(readAll(dest.filePath("file.txt")) == "original-content"); // untouched
    REQUIRE(readAll(dest.filePath("file (2).txt")) == "new-content");  // copied alongside it

    // completedPairs must record the *actual* destination used after the on-conflict
    // rename, not the original "file.txt" the job was constructed with -- otherwise
    // undoing this copy would try to trash the pre-existing "file.txt" instead of the
    // new "file (2).txt" it's actually responsible for.
    REQUIRE(result.completedPairs.size() == 1);
    REQUIRE(result.completedPairs.first().first == source.filePath("file.txt"));
    REQUIRE(result.completedPairs.first().second == dest.filePath("file (2).txt"));
}

TEST_CASE("Move mode removes the source file after a successful copy", "[CopyJob]") {
    QtEventLoopFixture fixture;

    QTemporaryDir sourceDir;
    QTemporaryDir destDir;
    REQUIRE(sourceDir.isValid());
    REQUIRE(destDir.isValid());
    QDir source(sourceDir.path());
    QDir dest(destDir.path());

    { QFile f(source.filePath("file.txt")); f.open(QIODevice::WriteOnly); f.write("move-me"); }

    CopyOptions options;
    options.moveAfterCopy = true;
    CopyJob job({ source.filePath("file.txt") }, destDir.path(), options);

    CopyResult result;
    runUntilFinished(job, result);

    REQUIRE_FALSE(result.wasCancelled);
    REQUIRE(result.errors.isEmpty());
    REQUIRE(readAll(dest.filePath("file.txt")) == "move-me");
    REQUIRE_FALSE(QFile::exists(source.filePath("file.txt")));

    // What MainWindow's undo stack needs to move this file back to where it came from.
    REQUIRE(result.completedPairs.size() == 1);
    REQUIRE(result.completedPairs.first().first == source.filePath("file.txt"));
    REQUIRE(result.completedPairs.first().second == dest.filePath("file.txt"));
}

TEST_CASE("Move mode sweeps an emptied source directory but leaves a skipped one intact",
          "[CopyJob]") {
    QtEventLoopFixture fixture;

    QTemporaryDir sourceDir;
    QTemporaryDir destDir;
    REQUIRE(sourceDir.isValid());
    REQUIRE(destDir.isValid());
    QDir source(sourceDir.path());
    QDir dest(destDir.path());

    REQUIRE(source.mkdir("moved_dir"));
    { QFile f(source.filePath("moved_dir/a.txt")); f.open(QIODevice::WriteOnly); f.write("a"); }
    REQUIRE(source.mkdir("skipped_dir"));
    { QFile f(source.filePath("skipped_dir/b.txt")); f.open(QIODevice::WriteOnly); f.write("b"); }
    // Pre-existing collision in dest for skipped_dir/b.txt: Skip policy leaves it (and
    // therefore its source) untouched, so that source directory must survive the sweep.
    REQUIRE(dest.mkdir("skipped_dir"));
    { QFile f(dest.filePath("skipped_dir/b.txt")); f.open(QIODevice::WriteOnly); f.write("already-here"); }

    CopyOptions options;
    options.moveAfterCopy = true;
    options.overwrite = OverwritePolicy::Skip;
    CopyJob job({ source.filePath("moved_dir"), source.filePath("skipped_dir") }, destDir.path(), options);

    CopyResult result;
    runUntilFinished(job, result);

    REQUIRE_FALSE(result.wasCancelled);
    REQUIRE(result.errors.isEmpty());
    REQUIRE_FALSE(QFileInfo(source.filePath("moved_dir")).exists());
    REQUIRE(QFileInfo(source.filePath("skipped_dir/b.txt")).exists());
}

TEST_CASE("Cancelling mid-copy stops before every file completes", "[CopyJob]") {
    QtEventLoopFixture fixture;

    QTemporaryDir sourceDir;
    QTemporaryDir destDir;
    REQUIRE(sourceDir.isValid());
    REQUIRE(destDir.isValid());
    QDir source(sourceDir.path());

    QVector<QString> sources;
    for (int i = 0; i < 50; ++i) {
        const QString name = QStringLiteral("file_%1.txt").arg(i);
        QFile f(source.filePath(name));
        f.open(QIODevice::WriteOnly);
        f.write(QByteArray(1024, 'x')); // large enough that cancel can plausibly beat completion
        sources.push_back(source.filePath(name));
    }

    CopyOptions options;
    options.maxDegreeOfParallelism = 1; // force serial execution so cancel reliably wins the race
    CopyJob job(sources, destDir.path(), options);
    job.cancel(); // cancel before start(): every file must observe the flag and no-op

    CopyResult result;
    runUntilFinished(job, result);

    REQUIRE(result.wasCancelled);
    REQUIRE(result.filesCopied < result.totalFiles);
}

TEST_CASE("Pausing before start blocks the copy until resumed", "[CopyJob]") {
    QtEventLoopFixture fixture;

    QTemporaryDir sourceDir;
    QTemporaryDir destDir;
    REQUIRE(sourceDir.isValid());
    REQUIRE(destDir.isValid());
    QDir source(sourceDir.path());

    const QByteArray content(3 * 1024 * 1024, 'p'); // multi-chunk at CopyJob's 1 MiB chunk size
    {
        QFile f(source.filePath("big.bin"));
        REQUIRE(f.open(QIODevice::WriteOnly));
        f.write(content);
    }

    CopyOptions options;
    options.maxDegreeOfParallelism = 1;
    CopyJob job({ source.filePath("big.bin") }, destDir.path(), options);
    job.pause();
    REQUIRE(job.isPaused());

    bool finishedTooEarly = false;
    QObject::connect(&job, &CopyJob::finished, &job, [&](const CopyResult&) { finishedTooEarly = true; });

    job.start();

    // Give the worker thread ample opportunity to run if it weren't actually paused.
    QEventLoop waitLoop;
    QTimer::singleShot(400, &waitLoop, &QEventLoop::quit);
    waitLoop.exec();
    REQUIRE_FALSE(finishedTooEarly);

    job.resume();
    REQUIRE_FALSE(job.isPaused());

    CopyResult result;
    QEventLoop finishLoop;
    QObject::connect(&job, &CopyJob::finished, &finishLoop, [&](const CopyResult& r) {
        result = r;
        finishLoop.quit();
    });
    QTimer safetyTimeout;
    safetyTimeout.setSingleShot(true);
    QObject::connect(&safetyTimeout, &QTimer::timeout, &finishLoop, &QEventLoop::quit);
    safetyTimeout.start(10000);
    finishLoop.exec();

    REQUIRE(result.filesCopied == 1);
    REQUIRE(result.errors.isEmpty());
    QFile destFile(QDir(destDir.path()).filePath("big.bin"));
    REQUIRE(destFile.open(QIODevice::ReadOnly));
    REQUIRE(destFile.readAll() == content);
}

TEST_CASE("OverwriteIfNewer replaces only when the source is newer", "[CopyJob]") {
    QtEventLoopFixture fixture;

    QTemporaryDir sourceDir;
    QTemporaryDir destDir;
    REQUIRE(sourceDir.isValid());
    REQUIRE(destDir.isValid());
    QDir source(sourceDir.path());
    QDir dest(destDir.path());

    const QDateTime old = QDateTime::fromSecsSinceEpoch(1'700'000'000);
    const QDateTime recent = old.addSecs(3600);
    const auto make = [](const QString& path, const QByteArray& data, const QDateTime& mtime) {
        QFile f(path);
        REQUIRE(f.open(QIODevice::WriteOnly));
        f.write(data);
        f.flush(); // a buffered write would otherwise update the mtime again at close() on Linux
        f.setFileTime(mtime, QFileDevice::FileModificationTime);
    };
    make(source.filePath("newer.txt"), "NEW", recent);
    make(dest.filePath("newer.txt"), "old", old);
    make(source.filePath("older.txt"), "OLDER-SOURCE", old);
    make(dest.filePath("older.txt"), "keep-me", recent);

    CopyOptions options;
    options.overwrite = OverwritePolicy::OverwriteIfNewer;
    CopyJob job({ source.filePath("newer.txt"), source.filePath("older.txt") }, destDir.path(), options);

    CopyResult result;
    runUntilFinished(job, result);

    REQUIRE(result.errors.isEmpty());
    REQUIRE(readAll(dest.filePath("newer.txt")) == "NEW");
    REQUIRE(readAll(dest.filePath("older.txt")) == "keep-me");
}

TEST_CASE("Not enough free space aborts before copying anything", "[CopyJob]") {
    QtEventLoopFixture fixture;

    QTemporaryDir sourceDir;
    QTemporaryDir destDir;
    REQUIRE(sourceDir.isValid());
    REQUIRE(destDir.isValid());
    QDir source(sourceDir.path());
    QDir dest(destDir.path());
    { QFile f(source.filePath("big.bin")); REQUIRE(f.open(QIODevice::WriteOnly)); f.write(QByteArray(5000, 'x')); }

    CopyOptions options;
    options.availableBytesOverride = 1000; // pretend the destination is nearly full
    CopyJob job({ source.filePath("big.bin") }, destDir.path(), options);

    CopyResult result;
    runUntilFinished(job, result);

    REQUIRE(result.errors.size() == 1);
    REQUIRE(result.errors.first().message.contains("Espacio insuficiente"));
    REQUIRE_FALSE(QFileInfo::exists(dest.filePath("big.bin")));
    REQUIRE(result.filesCopied == 0);
}
