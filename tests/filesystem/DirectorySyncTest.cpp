// SPDX-License-Identifier: GPL-3.0-or-later
#include "filesystem/DirectorySync.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>

#include <catch2/catch_test_macros.hpp>

using namespace rc::filesystem;

namespace {
void write(const QString& path, const QByteArray& data, const QDateTime& mtime) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    REQUIRE(f.open(QIODevice::WriteOnly));
    f.write(data);
    f.flush(); // on Linux the buffered write would otherwise update the mtime again at close()
    f.setFileTime(mtime, QFileDevice::FileModificationTime);
    f.close();
}

SyncStatus statusOf(const QVector<SyncItem>& items, const QString& rel) {
    for (const auto& i : items) {
        if (i.relativePath == rel)
            return i.status;
    }
    FAIL("missing item " << rel.toStdString());
    return SyncStatus::Equal;
}
} // namespace

TEST_CASE("compareTrees classifies each file by presence and age", "[DirectorySync]") {
    QTemporaryDir l, r;
    REQUIRE(l.isValid());
    REQUIRE(r.isValid());
    const QDateTime t0 = QDateTime::fromSecsSinceEpoch(1'700'000'000);
    const QDateTime t1 = t0.addSecs(3600);

    write(l.filePath("same.txt"), "abc", t0);
    write(r.filePath("same.txt"), "abc", t0);
    write(l.filePath("sub/onlyleft.txt"), "x", t0);
    write(r.filePath("onlyright.txt"), "y", t0);
    write(l.filePath("newer_left.txt"), "new", t1);
    write(r.filePath("newer_left.txt"), "old", t0);
    write(l.filePath("newer_right.txt"), "old", t0);
    write(r.filePath("newer_right.txt"), "new", t1);

    const auto items = compareTrees(l.path(), r.path());
    REQUIRE(items.size() == 5);
    CHECK(statusOf(items, "same.txt") == SyncStatus::Equal);
    CHECK(statusOf(items, "sub/onlyleft.txt") == SyncStatus::OnlyLeft);
    CHECK(statusOf(items, "onlyright.txt") == SyncStatus::OnlyRight);
    CHECK(statusOf(items, "newer_left.txt") == SyncStatus::LeftNewer);
    CHECK(statusOf(items, "newer_right.txt") == SyncStatus::RightNewer);
}

TEST_CASE("compareTrees flags a file-vs-directory clash as a conflict", "[DirectorySync]") {
    QTemporaryDir l, r;
    const QDateTime t0 = QDateTime::fromSecsSinceEpoch(1'700'000'000);
    write(l.filePath("thing"), "f", t0);
    write(r.filePath("thing/inner.txt"), "g", t0);
    const auto items = compareTrees(l.path(), r.path());
    CHECK(statusOf(items, "thing") == SyncStatus::Conflict);
}
