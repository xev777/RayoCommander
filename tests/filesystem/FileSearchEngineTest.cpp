// SPDX-License-Identifier: GPL-3.0-or-later
#include "filesystem/FileSearchEngine.h"

#include <QCoreApplication>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTimer>

#include <catch2/catch_test_macros.hpp>

using namespace rc::filesystem;

namespace {

struct QtEventLoopFixture {
    int argc = 1;
    char argv0[8] = "rc_test";
    char* argv[1] = { argv0 };
    QCoreApplication app{ argc, argv };
};

int runSearch(FileSearchEngine& engine, QVector<SearchResult>& outResults, bool& outCancelled) {
    QEventLoop loop;
    int total = 0;
    QObject::connect(&engine, &FileSearchEngine::resultsFound, &loop,
                      [&](QVector<SearchResult> batch) { outResults += batch; });
    QObject::connect(&engine, &FileSearchEngine::finished, &loop, [&](int totalMatches, bool cancelled) {
        total = totalMatches;
        outCancelled = cancelled;
        loop.quit();
    });

    QTimer safetyTimeout;
    safetyTimeout.setSingleShot(true);
    QObject::connect(&safetyTimeout, &QTimer::timeout, &loop, &QEventLoop::quit);
    safetyTimeout.start(10000);

    engine.start();
    loop.exec();
    return total;
}

void writeFile(const QString& path, const QByteArray& content) {
    QFile f(path);
    f.open(QIODevice::WriteOnly);
    f.write(content);
}

} // namespace

TEST_CASE("FileSearchEngine matches recursively by wildcard name pattern", "[FileSearchEngine]") {
    QtEventLoopFixture fixture;

    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    QDir root(dir.path());
    REQUIRE(root.mkdir("subdir"));
    writeFile(root.filePath("report.txt"), "hello");
    writeFile(root.filePath("photo.jpg"), "binary");
    writeFile(root.filePath("subdir/notes.txt"), "world");

    SearchOptions options;
    options.startDirectories = { dir.path() };
    options.namePattern = QStringLiteral("*.txt");

    FileSearchEngine engine(options);
    QVector<SearchResult> results;
    bool cancelled = false;
    const int total = runSearch(engine, results, cancelled);

    REQUIRE_FALSE(cancelled);
    REQUIRE(total == 2);
    QStringList names;
    for (const auto& r : results)
        names << QFileInfo(r.path).fileName();
    names.sort();
    REQUIRE(names == QStringList{ QStringLiteral("notes.txt"), QStringLiteral("report.txt") });
}

TEST_CASE("FileSearchEngine content search matches only files containing the text", "[FileSearchEngine]") {
    QtEventLoopFixture fixture;

    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    QDir root(dir.path());
    writeFile(root.filePath("has_needle.txt"), "the quick TARGET fox");
    writeFile(root.filePath("no_needle.txt"), "nothing interesting here");

    SearchOptions options;
    options.startDirectories = { dir.path() };
    options.namePattern = QStringLiteral("*.txt");
    options.contentText = QStringLiteral("target"); // lowercase: content search is case-insensitive

    FileSearchEngine engine(options);
    QVector<SearchResult> results;
    bool cancelled = false;
    const int total = runSearch(engine, results, cancelled);

    REQUIRE_FALSE(cancelled);
    REQUIRE(total == 1);
    REQUIRE(QFileInfo(results.first().path).fileName() == QStringLiteral("has_needle.txt"));
}

TEST_CASE("FileSearchEngine walks every root in startDirectories, for the 'todo el equipo' scope",
          "[FileSearchEngine]") {
    QtEventLoopFixture fixture;

    QTemporaryDir dirA;
    QTemporaryDir dirB;
    REQUIRE(dirA.isValid());
    REQUIRE(dirB.isValid());
    writeFile(QDir(dirA.path()).filePath("first.log"), "a");
    writeFile(QDir(dirB.path()).filePath("second.log"), "b");

    SearchOptions options;
    options.startDirectories = { dirA.path(), dirB.path() };
    options.namePattern = QStringLiteral("*.log");

    FileSearchEngine engine(options);
    QVector<SearchResult> results;
    bool cancelled = false;
    const int total = runSearch(engine, results, cancelled);

    REQUIRE_FALSE(cancelled);
    REQUIRE(total == 2);
    QStringList names;
    for (const auto& r : results)
        names << QFileInfo(r.path).fileName();
    names.sort();
    REQUIRE(names == QStringList{ QStringLiteral("first.log"), QStringLiteral("second.log") });
}

TEST_CASE("FileSearchEngine does not follow a symlinked directory into an infinite loop", "[FileSearchEngine]") {
    QtEventLoopFixture fixture;

    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    QDir root(dir.path());
    REQUIRE(root.mkdir("real"));
    writeFile(root.filePath("real/target.txt"), "hello");

    // A symlink back to the search root itself: if the walk ever followed it, "loop" would
    // recurse into "real" -> back to the root -> "loop" -> "real" -> ... forever. See the
    // matching DirectoryListing test for why link creation is verified rather than assumed
    // to have produced a real reparse point (Windows privilege requirements).
    const QString linkPath = root.filePath("loop");
    if (!QFile::link(dir.path(), linkPath))
        return;
    if (!QFileInfo(linkPath).isSymLink())
        return;

    SearchOptions options;
    options.startDirectories = { dir.path() };
    options.namePattern = QStringLiteral("*.txt");

    FileSearchEngine engine(options);
    QVector<SearchResult> results;
    bool cancelled = false;
    const int total = runSearch(engine, results, cancelled);

    // The 10s safety timeout in runSearch() would otherwise be the only thing stopping an
    // infinite-recursion regression -- REQUIRE_FALSE(cancelled) below fails fast instead
    // of just quietly timing out if that ever comes back.
    REQUIRE_FALSE(cancelled);
    REQUIRE(total == 1);
    REQUIRE(QFileInfo(results.first().path).fileName() == QStringLiteral("target.txt"));
}
