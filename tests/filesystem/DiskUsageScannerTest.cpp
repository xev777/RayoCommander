// SPDX-License-Identifier: GPL-3.0-or-later
#include "filesystem/DiskUsageScanner.h"

#include <QCoreApplication>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QTemporaryDir>
#include <QTimer>

#include <catch2/catch_test_macros.hpp>

using namespace rc::filesystem;

namespace {

/// DiskUsageScanner reports completion via a queued connection from its worker thread,
/// so the test needs a running Qt event loop -- same fixture pattern as CopyJobTest.
struct QtEventLoopFixture {
    int argc = 1;
    char argv0[8] = "rc_test";
    char* argv[1] = { argv0 };
    QCoreApplication app{ argc, argv };
};

std::shared_ptr<DiskUsageNode> runScan(DiskUsageScanner& scanner, bool& outCancelled) {
    QEventLoop loop;
    std::shared_ptr<DiskUsageNode> result;
    QObject::connect(&scanner, &DiskUsageScanner::finished, &loop,
                      [&](std::shared_ptr<DiskUsageNode> root, bool cancelled) {
                          result = root;
                          outCancelled = cancelled;
                          loop.quit();
                      });

    QTimer safetyTimeout;
    safetyTimeout.setSingleShot(true);
    QObject::connect(&safetyTimeout, &QTimer::timeout, &loop, &QEventLoop::quit);
    safetyTimeout.start(10000);

    scanner.start();
    loop.exec();
    return result;
}

void writeFile(const QString& path, qint64 sizeBytes) {
    QFile f(path);
    f.open(QIODevice::WriteOnly);
    f.write(QByteArray(static_cast<int>(sizeBytes), 'x'));
}

} // namespace

TEST_CASE("DiskUsageScanner sums sizes recursively and sorts children by size", "[DiskUsageScanner]") {
    QtEventLoopFixture fixture;

    // Files at or above kSmallFileBytes stay as individual nodes; use sizes on both sides of the threshold.
    const qint64 big = DiskUsageScanner::kSmallFileBytes * 4;
    const qint64 medium = DiskUsageScanner::kSmallFileBytes * 2;
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    QDir root(dir.path());
    REQUIRE(root.mkdir("subdir"));
    writeFile(root.filePath("small.bin"), 10);
    writeFile(root.filePath("big.bin"), big);
    writeFile(root.filePath("subdir/nested.bin"), medium);

    DiskUsageScanner scanner(dir.path());
    bool cancelled = false;
    auto result = runScan(scanner, cancelled);

    REQUIRE(result != nullptr);
    REQUIRE_FALSE(cancelled);
    REQUIRE(result->isDir);
    REQUIRE(result->sizeBytes == 10 + big + medium); // every file counts toward the totals...
    REQUIRE(result->fileCount == 3);

    // ...but the 10-byte file is folded into one "small files" node instead of getting a node of its own.
    REQUIRE(result->children.size() == 3);
    // Sorted descending by size: big.bin > subdir > the small-files stand-in.
    REQUIRE(result->children[0]->name == QStringLiteral("big.bin"));
    REQUIRE(result->children[0]->sizeBytes == big);
    REQUIRE(result->children[1]->name == QStringLiteral("subdir"));
    REQUIRE(result->children[1]->sizeBytes == medium);
    REQUIRE(result->children[1]->isDir);
    REQUIRE(result->children[2]->isAggregate);
    REQUIRE(result->children[2]->fileCount == 1);
    REQUIRE(result->children[2]->sizeBytes == 10);
    REQUIRE(result->children[2]->path().isEmpty()); // not a real path: must never be handed to delete/open

    // Parent pointers are what let DiskUsageDialog patch ancestor totals after a delete
    // without a full rescan.
    REQUIRE(result->children[1]->parent == result.get());
    REQUIRE(result->children[1]->children.first()->parent == result->children[1].get());

    // Only the root stores a path string; everyone else rebuilds it from the chain.
    REQUIRE(result->children[1]->absolutePath.isEmpty());
    REQUIRE(QDir::cleanPath(result->children[0]->path()) == QDir::cleanPath(root.filePath("big.bin")));
    REQUIRE(QDir::cleanPath(result->children[1]->children.first()->path()) == QDir::cleanPath(root.filePath("subdir/nested.bin")));
}

TEST_CASE("DiskUsageScanner cancellation reports a partial tree instead of hanging", "[DiskUsageScanner]") {
    QtEventLoopFixture fixture;

    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    QDir root(dir.path());
    for (int i = 0; i < 20; ++i)
        writeFile(root.filePath(QStringLiteral("file_%1.bin").arg(i)), 10);

    DiskUsageScanner scanner(dir.path());
    scanner.cancel(); // cancel before start(): the walk must observe the flag right away

    bool cancelled = false;
    auto result = runScan(scanner, cancelled);

    REQUIRE(cancelled);
    REQUIRE(result != nullptr); // a (possibly empty) partial tree, never a null/crash
}
