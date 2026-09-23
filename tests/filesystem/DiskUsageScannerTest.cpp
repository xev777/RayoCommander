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

    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    QDir root(dir.path());
    REQUIRE(root.mkdir("subdir"));
    writeFile(root.filePath("small.bin"), 10);
    writeFile(root.filePath("big.bin"), 1000);
    writeFile(root.filePath("subdir/nested.bin"), 100);

    DiskUsageScanner scanner(dir.path());
    bool cancelled = false;
    auto result = runScan(scanner, cancelled);

    REQUIRE(result != nullptr);
    REQUIRE_FALSE(cancelled);
    REQUIRE(result->isDir);
    REQUIRE(result->sizeBytes == 1110);
    REQUIRE(result->fileCount == 3);

    REQUIRE(result->children.size() == 3);
    // Sorted descending by size: big.bin (1000) > subdir (100) > small.bin (10).
    REQUIRE(result->children[0]->name == QStringLiteral("big.bin"));
    REQUIRE(result->children[0]->sizeBytes == 1000);
    REQUIRE(result->children[1]->name == QStringLiteral("subdir"));
    REQUIRE(result->children[1]->sizeBytes == 100);
    REQUIRE(result->children[1]->isDir);
    REQUIRE(result->children[2]->name == QStringLiteral("small.bin"));

    // Parent pointers are what let DiskUsageDialog patch ancestor totals after a delete
    // without a full rescan.
    REQUIRE(result->children[1]->parent == result.get());
    REQUIRE(result->children[1]->children.first()->parent == result->children[1].get());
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
