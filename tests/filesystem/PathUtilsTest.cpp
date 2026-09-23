// SPDX-License-Identifier: GPL-3.0-or-later
#include "filesystem/PathUtils.h"

#include <catch2/catch_test_macros.hpp>

using namespace rc::filesystem;

TEST_CASE("A normal relative entry stays inside the destination", "[PathUtils][ZipSlip]") {
    REQUIRE(isSafeExtractionPath("/home/user/extracted", "file.txt"));
    REQUIRE(isSafeExtractionPath("/home/user/extracted", "subdir/file.txt"));
    REQUIRE(isSafeExtractionPath("/home/user/extracted", "a/b/c/d.txt"));
}

TEST_CASE("A parent-directory escape is rejected", "[PathUtils][ZipSlip]") {
    REQUIRE_FALSE(isSafeExtractionPath("/home/user/extracted", "../evil.txt"));
    REQUIRE_FALSE(isSafeExtractionPath("/home/user/extracted", "../../../etc/passwd"));
    REQUIRE_FALSE(isSafeExtractionPath("/home/user/extracted", "subdir/../../evil.txt"));
    REQUIRE_FALSE(isSafeExtractionPath("/home/user/extracted", "..\\evil.txt")); // Windows-style separator
}

TEST_CASE("An absolute entry path is rejected", "[PathUtils][ZipSlip]") {
    REQUIRE_FALSE(isSafeExtractionPath("/home/user/extracted", "/etc/passwd"));
    REQUIRE_FALSE(isSafeExtractionPath("C:/Users/me/extracted", "C:/Windows/evil.dll"));
}

TEST_CASE("An empty entry path is rejected", "[PathUtils][ZipSlip]") {
    REQUIRE_FALSE(isSafeExtractionPath("/home/user/extracted", ""));
}
