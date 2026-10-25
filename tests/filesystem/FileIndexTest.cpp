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

void waitForReady(FileIndex& index) {
    QEventLoop loop;
    QObject::connect(&index, &FileIndex::ready, &loop, &QEventLoop::quit);
    QTimer safety;
    safety.setSingleShot(true);
    QObject::connect(&safety, &QTimer::timeout, &loop, &QEventLoop::quit);
    safety.start(15000);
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
