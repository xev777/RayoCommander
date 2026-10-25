// SPDX-License-Identifier: GPL-3.0-or-later
#include "operations/ConflictScan.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>

#include <catch2/catch_test_macros.hpp>

using namespace rc::operations;

namespace {
void write(const QString& path, const QByteArray& data) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    REQUIRE(f.open(QIODevice::WriteOnly));
    f.write(data);
}
} // namespace

TEST_CASE("findConflicts reports existing destination files, including inside folders", "[ConflictScan]") {
    QTemporaryDir src, dst;
    REQUIRE(src.isValid());
    REQUIRE(dst.isValid());
    write(src.filePath("a.txt"), "new content");
    write(dst.filePath("a.txt"), "old");
    write(src.filePath("b.txt"), "only in source");
    write(src.filePath("folder/inner.txt"), "x");
    write(dst.filePath("folder/inner.txt"), "yy");
    write(src.filePath("folder/fresh.txt"), "z");

    const auto result = findConflicts({ src.filePath("a.txt"), src.filePath("b.txt"), src.filePath("folder") }, dst.path());
    REQUIRE(result.conflicts.size() == 2);
    QStringList names;
    for (const auto& c : result.conflicts)
        names << c.name;
    CHECK(names.contains("a.txt"));
    CHECK(names.contains("folder/inner.txt"));
    for (const auto& c : result.conflicts) {
        if (c.name == "a.txt") {
            CHECK(c.sourceSize == 11);
            CHECK(c.destSize == 3);
        }
    }
    CHECK(result.sameFileSources.isEmpty());
}

TEST_CASE("findConflicts flags a file copied onto itself instead of listing a conflict", "[ConflictScan]") {
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    write(dir.filePath("same.txt"), "data");
    const auto result = findConflicts({ dir.filePath("same.txt") }, dir.path());
    CHECK(result.conflicts.isEmpty());
    REQUIRE(result.sameFileSources.size() == 1);
}

TEST_CASE("findConflicts returns nothing when the destination is clear", "[ConflictScan]") {
    QTemporaryDir src, dst;
    write(src.filePath("a.txt"), "x");
    const auto result = findConflicts({ src.filePath("a.txt") }, dst.path());
    CHECK(result.conflicts.isEmpty());
    CHECK(result.sameFileSources.isEmpty());
}
