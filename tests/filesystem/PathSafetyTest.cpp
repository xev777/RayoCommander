// SPDX-License-Identifier: GPL-3.0-or-later
#include "filesystem/PathSafety.h"

#include <QDir>
#include <QStandardPaths>

#include <catch2/catch_test_macros.hpp>

using namespace rc::filesystem;

TEST_CASE("invalidNameReason rejects the usual typing slips", "[PathSafety]") {
    CHECK(invalidNameReason("informe final.docx").isEmpty());
    CHECK(invalidNameReason("a.b.c").isEmpty());
    CHECK_FALSE(invalidNameReason("").isEmpty());
    CHECK_FALSE(invalidNameReason("   ").isEmpty());
    CHECK_FALSE(invalidNameReason("..").isEmpty());
    CHECK_FALSE(invalidNameReason("a/b").isEmpty());
    CHECK_FALSE(invalidNameReason(QString(300, 'x')).isEmpty());
#ifdef Q_OS_WIN
    CHECK_FALSE(invalidNameReason("a:b").isEmpty());
    CHECK_FALSE(invalidNameReason("what?").isEmpty());
    CHECK_FALSE(invalidNameReason("pipe|name").isEmpty());
    CHECK_FALSE(invalidNameReason("trailing.").isEmpty());
    CHECK_FALSE(invalidNameReason("trailing ").isEmpty());
    CHECK_FALSE(invalidNameReason("CON").isEmpty());
    CHECK_FALSE(invalidNameReason("nul.txt").isEmpty());
    CHECK_FALSE(invalidNameReason("Com3").isEmpty());
    CHECK(invalidNameReason("console.txt").isEmpty()); // only the exact reserved stems are special
#endif
}

TEST_CASE("invalidRelativePathReason validates every segment", "[PathSafety]") {
    CHECK(invalidRelativePathReason("a/b/c").isEmpty());
    CHECK_FALSE(invalidRelativePathReason("").isEmpty());
    CHECK_FALSE(invalidRelativePathReason("ok/../bad").isEmpty());
}

TEST_CASE("protectedPathReason blocks drives, system folders and the profile folder", "[PathSafety]") {
#ifdef Q_OS_WIN
    CHECK_FALSE(protectedPathReason("C:/").isEmpty());
    CHECK_FALSE(protectedPathReason("C:\\").isEmpty());
    CHECK_FALSE(protectedPathReason("C:/Windows").isEmpty());
    CHECK_FALSE(protectedPathReason("c:\\windows\\").isEmpty());
    CHECK_FALSE(protectedPathReason("C:/Program Files").isEmpty());
    CHECK_FALSE(protectedPathReason("C:/Users").isEmpty());
    CHECK_FALSE(protectedPathReason(QStandardPaths::writableLocation(QStandardPaths::HomeLocation)).isEmpty());
    CHECK(protectedPathReason("C:/Users/someone/Documents/informe.docx").isEmpty());
    CHECK(protectedPathReason("D:/Proyectos").isEmpty());
    CHECK(isInsideSystemArea("C:/Windows/System32/drivers/etc/hosts"));
    CHECK_FALSE(isInsideSystemArea("D:/Proyectos/Windows"));
#else
    CHECK_FALSE(protectedPathReason("/").isEmpty());
    CHECK_FALSE(protectedPathReason("/usr").isEmpty());
    CHECK(protectedPathReason("/tmp/whatever").isEmpty());
#endif
}

TEST_CASE("isSameOrInside refuses copying a folder into itself", "[PathSafety]") {
    CHECK(isSameOrInside("/data/a", "/data/a"));
    CHECK(isSameOrInside("/data/a/b/c", "/data/a"));
    CHECK_FALSE(isSameOrInside("/data/ab", "/data/a")); // sibling with a shared name prefix
    CHECK_FALSE(isSameOrInside("/data", "/data/a"));
    CHECK(isSameOrInside("/data/a/../a/b", "/data/a")); // normalised first
}
