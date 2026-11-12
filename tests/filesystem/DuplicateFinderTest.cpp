// SPDX-License-Identifier: GPL-3.0-or-later
#include "filesystem/DuplicateFinder.h"

#include <catch2/catch_test_macros.hpp>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>

using namespace rc::filesystem;

namespace {
void write(const QString& path, const QByteArray& data) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    REQUIRE(f.open(QIODevice::WriteOnly));
    f.write(data);
}
} // namespace

TEST_CASE("identical files are grouped, near-identical ones are not", "[DuplicateFinder]") {
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    const QString r = dir.path();
    const QByteArray big(300 * 1024, 'x');
    QByteArray bigDifferentAtEnd = big;
    bigDifferentAtEnd[big.size() - 1] = 'y'; // same size, same first 64 KB: only the full hash tells them apart

    write(r + "/a.bin", big);
    write(r + "/sub/b.bin", big);
    write(r + "/sub/deeper/c.bin", big);
    write(r + "/d.bin", bigDifferentAtEnd);
    write(r + "/small1.txt", "hello");
    write(r + "/small2.txt", "hello");
    write(r + "/other.txt", "world");
    write(r + "/empty1", "");
    write(r + "/empty2", "");

    std::atomic<bool> cancel{false};
    const auto groups = findDuplicates(r, 1, cancel);
    REQUIRE(groups.size() == 2);
    // biggest waste first: 3 x 300 KB beats 2 x 5 bytes
    CHECK(groups[0].paths.size() == 3);
    CHECK(groups[0].size == big.size());
    CHECK(groups[0].wastedBytes() == 2 * big.size());
    CHECK(groups[1].paths.size() == 2);
    for (const auto& g : groups)
        for (const QString& p : g.paths)
            CHECK_FALSE(p.endsWith("d.bin"));
}

TEST_CASE("the minimum size and cancellation are honoured", "[DuplicateFinder]") {
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    write(dir.path() + "/s1.txt", "hello");
    write(dir.path() + "/s2.txt", "hello");

    std::atomic<bool> cancel{false};
    CHECK(findDuplicates(dir.path(), 100, cancel).isEmpty()); // both smaller than the minimum
    cancel = true;
    CHECK(findDuplicates(dir.path(), 1, cancel).isEmpty());
}
