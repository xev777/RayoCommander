// SPDX-License-Identifier: GPL-3.0-or-later
#include "filesystem/EmptyFolders.h"
#include "operations/CopyVerify.h"

#include <catch2/catch_test_macros.hpp>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>

using namespace rc;

namespace {
void write(const QString& path, const QByteArray& data) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    REQUIRE(f.open(QIODevice::WriteOnly));
    f.write(data);
}
} // namespace

TEST_CASE("only the outermost empty folders are reported", "[EmptyFolders]") {
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    const QString r = dir.path();
    QDir().mkpath(r + "/empty");
    QDir().mkpath(r + "/chain/a/b/c");           // empty all the way down: reported as "chain" only
    QDir().mkpath(r + "/mixed/emptyChild");       // mixed has a file, so only emptyChild is reported
    write(r + "/mixed/file.txt", "x");
    QDir().mkpath(r + "/full/sub");
    write(r + "/full/sub/data.bin", "y");

    std::atomic<bool> cancel{false};
    QStringList found = filesystem::findEmptyFolders(r, cancel);
    for (QString& p : found)
        p = QDir(r).relativeFilePath(p);
    found.sort();
    CHECK(found == QStringList({"chain", "empty", "mixed/emptyChild"}));
}

TEST_CASE("a folder holding only a hidden file is not empty; the root is never reported", "[EmptyFolders]") {
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    write(dir.path() + "/has/.hidden", "x");
    std::atomic<bool> cancel{false};
    CHECK(filesystem::findEmptyFolders(dir.path(), cancel).isEmpty());

    QTemporaryDir emptyRoot;
    QDir().mkpath(emptyRoot.path() + "/a/b");
    const QStringList found = filesystem::findEmptyFolders(emptyRoot.path(), cancel);
    REQUIRE(found.size() == 1);
    CHECK(QDir(emptyRoot.path()).relativeFilePath(found[0]) == "a");
}

TEST_CASE("verifyCopies tells identical files from altered, missing and truncated ones", "[CopyVerify]") {
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    const QString r = dir.path();
    const QByteArray data(3 * 1024 * 1024 + 17, 'z');
    QByteArray flipped = data;
    flipped[flipped.size() - 5] = 'q'; // difference only in the last chunk
    write(r + "/src1", data);
    write(r + "/dst1", data);
    write(r + "/src2", data);
    write(r + "/dst2", flipped);
    write(r + "/src3", data);
    write(r + "/dst3", data.left(1000));
    write(r + "/src4", data);

    QVector<QPair<QString, QString>> pairs = {
        {r + "/src1", r + "/dst1"}, {r + "/src2", r + "/dst2"}, {r + "/src3", r + "/dst3"}, {r + "/src4", r + "/missing"}};
    std::atomic<bool> cancel{false};
    qint64 lastDone = 0;
    const auto result = operations::verifyCopies(pairs, cancel, [&](qint64 done, qint64) { lastDone = done; });
    CHECK(result.checked == 4);
    CHECK(lastDone == 4);
    CHECK(result.different.size() == 2);
    CHECK(result.unreadable.size() == 1);
    CHECK_FALSE(result.allGood());

    const auto good = operations::verifyCopies({{r + "/src1", r + "/dst1"}}, cancel);
    CHECK(good.allGood());
}

TEST_CASE("holdsNoFiles notices a file saved after the search", "[EmptyFolders]") {
    QTemporaryDir dir;
    QDir().mkpath(dir.path() + "/x/y");
    CHECK(filesystem::holdsNoFiles(dir.path() + "/x"));
    write(dir.path() + "/x/y/late.txt", "x");
    CHECK_FALSE(filesystem::holdsNoFiles(dir.path() + "/x"));
}
