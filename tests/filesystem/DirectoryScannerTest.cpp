// SPDX-License-Identifier: GPL-3.0-or-later
#include "filesystem/DirectoryScanner.h"

#include <QCoreApplication>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QTemporaryDir>
#include <QTimer>

#include <catch2/catch_test_macros.hpp>

using namespace rc::filesystem;

namespace {

/// DirectoryScanner reports completion via a queued connection from its worker thread,
/// so the test needs a running Qt event loop -- same fixture pattern as
/// DiskUsageScannerTest/CopyJobTest.
struct QtEventLoopFixture {
    int argc = 1;
    char argv0[8] = "rc_test";
    char* argv[1] = { argv0 };
    QCoreApplication app{ argc, argv };
};

struct ScanResult {
    bool ok = false;
    QString resolvedPath;
    QVector<DirectoryEntry> entries;
    bool cancelled = false;
};

ScanResult runScan(DirectoryScanner& scanner) {
    QEventLoop loop;
    ScanResult result;
    QObject::connect(&scanner, &DirectoryScanner::finished, &loop,
                      [&](bool ok, const QString& resolvedPath, QVector<DirectoryEntry> entries, bool cancelled) {
                          result.ok = ok;
                          result.resolvedPath = resolvedPath;
                          result.entries = std::move(entries);
                          result.cancelled = cancelled;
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

} // namespace

TEST_CASE("DirectoryScanner lists immediate children, directories first then by name", "[DirectoryScanner]") {
    QtEventLoopFixture fixture;

    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    QDir root(dir.path());
    REQUIRE(root.mkdir("zdir"));
    REQUIRE(root.mkdir("adir"));
    { QFile f(root.filePath("bfile.txt")); REQUIRE(f.open(QIODevice::WriteOnly)); }
    { QFile f(root.filePath("afile.txt")); REQUIRE(f.open(QIODevice::WriteOnly)); }

    DirectoryScanner scanner(dir.path(), /*includeHidden=*/true);
    const ScanResult result = runScan(scanner);

    REQUIRE(result.ok);
    REQUIRE_FALSE(result.cancelled);
    REQUIRE(result.entries.size() == 4);
    // Directories first (alphabetical among themselves), then files (alphabetical).
    REQUIRE(result.entries[0].name == QStringLiteral("adir"));
    REQUIRE(result.entries[0].isDir);
    REQUIRE(result.entries[1].name == QStringLiteral("zdir"));
    REQUIRE(result.entries[1].isDir);
    REQUIRE(result.entries[2].name == QStringLiteral("afile.txt"));
    REQUIRE_FALSE(result.entries[2].isDir);
    REQUIRE(result.entries[3].name == QStringLiteral("bfile.txt"));
}

TEST_CASE("DirectoryScanner reports failure for a nonexistent path instead of an empty listing",
          "[DirectoryScanner]") {
    QtEventLoopFixture fixture;

    QTemporaryDir dir;
    REQUIRE(dir.isValid());

    DirectoryScanner scanner(dir.path() + "/does_not_exist", /*includeHidden=*/true);
    const ScanResult result = runScan(scanner);

    REQUIRE_FALSE(result.ok);
}

TEST_CASE("DirectoryScanner cancellation reports wasCancelled instead of hanging", "[DirectoryScanner]") {
    QtEventLoopFixture fixture;

    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    QDir root(dir.path());
    for (int i = 0; i < 20; ++i) {
        QFile f(root.filePath(QStringLiteral("file_%1.bin").arg(i)));
        REQUIRE(f.open(QIODevice::WriteOnly));
    }

    DirectoryScanner scanner(dir.path(), /*includeHidden=*/true);
    scanner.cancel(); // cancel before start(): the walk must observe the flag right away

    const ScanResult result = runScan(scanner);
    REQUIRE(result.cancelled);
}
