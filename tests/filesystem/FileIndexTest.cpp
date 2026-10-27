// SPDX-License-Identifier: GPL-3.0-or-later
#include "filesystem/FileIndex.h"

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

void waitForReady(FileIndex& index, int timeoutMs = 15000) {
    QEventLoop loop;
    QObject::connect(&index, &FileIndex::ready, &loop, &QEventLoop::quit);
    QTimer safety;
    safety.setSingleShot(true);
    QObject::connect(&safety, &QTimer::timeout, &loop, &QEventLoop::quit);
    safety.start(timeoutMs);
    loop.exec();
}

void touch(const QString& path) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    REQUIRE(f.open(QIODevice::WriteOnly));
    f.write("x");
}

} // namespace

TEST_CASE("FileIndex finds names by substring and wildcard, and drops deleted files", "[FileIndex]") {
    QtEventLoopFixture fixture;
    QTemporaryDir root, store;
    REQUIRE(root.isValid());
    REQUIRE(store.isValid());
    touch(root.filePath("docs/Report-2026.txt"));
    touch(root.filePath("docs/notes.md"));
    touch(root.filePath("pics/holiday.JPG"));
    touch(root.filePath("pics/deep/more/report-old.txt"));

    FileIndex index(store.filePath("index.bin"));
    index.rebuild({ root.path() });
    waitForReady(index);
    REQUIRE(index.hasData());

    CHECK(index.search("report").size() == 2);            // substring, case-insensitive, any depth
    CHECK(index.search("*.jpg").size() == 1);              // wildcard
    CHECK(index.search("notes; holiday").size() == 2);     // several terms
    CHECK(index.search("zzz-nothing").isEmpty());

    QFile::remove(root.filePath("docs/notes.md"));
    CHECK(index.search("notes").isEmpty()); // stale hit filtered out
}

TEST_CASE("FileIndex survives a save/load round trip", "[FileIndex]") {
    QtEventLoopFixture fixture;
    QTemporaryDir root, store;
    touch(root.filePath("alpha/beta.txt"));
    const QString file = store.filePath("index.bin");
    {
        FileIndex built(file);
        built.rebuild({ root.path() });
        waitForReady(built);
        REQUIRE(built.hasData());
    }
    FileIndex loaded(file);
    loaded.loadFromDisk();
    waitForReady(loaded);
    REQUIRE(loaded.hasData());
    CHECK(loaded.search("beta").size() == 1);
    CHECK(loaded.roots() == QStringList({ root.path() }));
}

TEST_CASE("FileIndex matches accented names in any case and can be unloaded", "[FileIndex]") {
    QtEventLoopFixture fixture;
    QTemporaryDir root, store;
    touch(root.filePath(QString::fromUtf8("Música/Canción Final.MP3")));
    touch(root.filePath("plain/readme.txt"));

    FileIndex index(store.filePath("index.bin"));
    index.rebuild({ root.path() });
    waitForReady(index);
    REQUIRE(index.hasData());

    CHECK(index.search(QString::fromUtf8("canción")).size() == 1);
    CHECK(index.search(QString::fromUtf8("CANCIÓN")).size() == 1); // typed in capitals, name has a lower-case accent
    CHECK(index.search(QString::fromUtf8("música")).size() >= 1);
    CHECK(index.search("*.mp3").size() == 1);

    index.unload();
    CHECK_FALSE(index.hasData());
    CHECK(index.search("readme").isEmpty()); // nothing loaded -> nothing found, and no crash

    index.ensureAvailable({ root.path() }); // reloads the saved snapshot
    waitForReady(index);
    CHECK(index.hasData());
    CHECK(index.search("readme").size() == 1);
}

#ifdef Q_OS_WIN
#include <qt_windows.h>
#include <psapi.h>
#pragma comment(lib, "psapi.lib")
#include <QElapsedTimer>
#include <iostream>

namespace {
double privateMegabytes() {
    PROCESS_MEMORY_COUNTERS_EX counters = {};
    GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&counters), sizeof(counters));
    return double(counters.PrivateUsage) / (1024.0 * 1024.0);
}
} // namespace

// Hidden by default (the leading "." tag): `rc_tests "[bench]"` indexes every local drive and reports the
// memory the index really needs, how long a query takes, and what is left after unloading it.
TEST_CASE("FileIndex memory and speed on the real drives", "[.][bench]") {
    QtEventLoopFixture fixture;
    QTemporaryDir store;
    const QString file = store.filePath("bench.bin");
    const double baseline = privateMegabytes();
    {
        FileIndex built(file);
        QElapsedTimer t;
        t.start();
        built.rebuild(FileIndex::defaultRoots());
        waitForReady(built, 900000);
        std::cout << "built " << built.entryCount() << " entries in " << t.elapsed() / 1000 << " s, private memory "
                  << privateMegabytes() - baseline << " MB above baseline" << std::endl;
    }
    std::cout << "after the builder is destroyed: " << privateMegabytes() - baseline << " MB above baseline" << std::endl;

    FileIndex index(file);
    QElapsedTimer t;
    t.start();
    index.loadFromDisk();
    waitForReady(index, 120000);
    std::cout << "loaded from disk in " << t.elapsed() << " ms: " << privateMegabytes() - baseline << " MB above baseline" << std::endl;
    REQUIRE(index.hasData());
    for (const char* q : { "rayocommander", "*.pdf", "windows", "e" }) {
        t.restart();
        const auto results = index.search(q, 2000);
        std::cout << "query '" << q << "': " << results.size() << " results in " << t.elapsed() << " ms" << std::endl;
    }
    index.unload();
    std::cout << "after unload: " << privateMegabytes() - baseline << " MB above baseline" << std::endl;
}
#endif

TEST_CASE("FileIndex refuses a corrupt or tampered snapshot", "[FileIndex]") {
    FileIndex::Data good;
    good.names = "a.txt\nb.txt\n";
    good.offsets = { 0, 6 };
    good.dirIndex = { 0, 1 };
    good.dirNames = "C:/\nusers\n";
    good.dirNameOffset = { 0, 4 };
    good.dirParent = { -1, 0 };
    REQUIRE(FileIndex::isConsistent(good));

    auto bad = good;
    bad.dirParent = { -1, 1 };       // a folder that is its own parent: dirPath() would never end
    CHECK_FALSE(FileIndex::isConsistent(bad));
    bad = good;
    bad.offsets = { 0, 999 };        // offset past the end of the names buffer
    CHECK_FALSE(FileIndex::isConsistent(bad));
    bad = good;
    bad.dirIndex = { 0, 7 };         // entry pointing at a folder that does not exist
    CHECK_FALSE(FileIndex::isConsistent(bad));
    bad = good;
    bad.offsets = { 6, 0 };          // offsets must increase
    CHECK_FALSE(FileIndex::isConsistent(bad));
    bad = good;
    bad.names = "a.txt\nb.txt";      // missing the final terminator
    CHECK_FALSE(FileIndex::isConsistent(bad));
}
