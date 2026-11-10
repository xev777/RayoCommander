// SPDX-License-Identifier: GPL-3.0-or-later
#include "operations/UpdateCheck.h"

#include <catch2/catch_test_macros.hpp>

using namespace rc::operations;

TEST_CASE("version comparison is numeric, not textual", "[UpdateCheck]") {
    CHECK(isNewerVersion("1.10.0", "1.9.2"));
    CHECK(isNewerVersion("v1.0.1", "1.0.0"));
    CHECK(isNewerVersion("2.0", "1.99.99"));
    CHECK_FALSE(isNewerVersion("1.0.0", "1.0.0"));
    CHECK_FALSE(isNewerVersion("1.0", "1.0.0"));
    CHECK_FALSE(isNewerVersion("1.0.0", "1.0.1"));
    CHECK(isNewerVersion("1.1.0-beta", "1.0.0")); // pre-release suffix ignored
}

TEST_CASE("a release answer is parsed and an error answer is not", "[UpdateCheck]") {
    const auto ok = parseLatestRelease(R"({"tag_name":"v1.2.0","html_url":"https://github.com/xev777/RayoCommander/releases/tag/v1.2.0"})");
    REQUIRE(ok.has_value());
    CHECK(ok->version == "1.2.0");
    CHECK(ok->pageUrl.toString() == "https://github.com/xev777/RayoCommander/releases/tag/v1.2.0");

    CHECK_FALSE(parseLatestRelease(R"({"message":"Not Found","status":"404"})").has_value());
    CHECK_FALSE(parseLatestRelease("not json").has_value());
    CHECK_FALSE(parseLatestRelease("").has_value());
}

TEST_CASE("a release page outside github.com is never trusted", "[UpdateCheck]") {
    const auto evil = parseLatestRelease(R"({"tag_name":"2.0.0","html_url":"https://evil.example.com/download.exe"})");
    REQUIRE(evil.has_value());
    CHECK(evil->pageUrl.host() == "github.com");
    CHECK_FALSE(isSafeReleaseUrl(QUrl("http://github.com/x")));
    CHECK_FALSE(isSafeReleaseUrl(QUrl("https://github.com.evil.com/x")));
    CHECK_FALSE(isSafeReleaseUrl(QUrl("https://user:pw@github.com/x")));
    CHECK(isSafeReleaseUrl(QUrl("https://github.com/xev777/RayoCommander/releases")));
}

TEST_CASE("the curl call is https-only", "[UpdateCheck]") {
    const QStringList args = latestReleaseCurlArgs();
    CHECK(args.contains("=https"));
    CHECK(args.last().startsWith("https://api.github.com/"));
}
