// SPDX-License-Identifier: GPL-3.0-or-later
#include "operations/RemoteCommand.h"

#include <catch2/catch_test_macros.hpp>

using namespace rc::operations;

TEST_CASE("Host and user validation rejects option-like and malformed values", "[RemoteCommand]") {
    CHECK(isValidHost("ftp.example.com"));
    CHECK(isValidHost("192.168.1.10"));
    CHECK(isValidHost("fe80::1"));
    CHECK_FALSE(isValidHost(""));
    CHECK_FALSE(isValidHost("-oProxyCommand=calc"));
    CHECK_FALSE(isValidHost("host name"));
    CHECK_FALSE(isValidHost("host;rm"));
    CHECK(isValidUser("alice"));
    CHECK_FALSE(isValidUser("-alice"));
    CHECK_FALSE(isValidUser("a:b"));
    CHECK_FALSE(isValidUser("a@b"));
    CHECK_FALSE(isValidUser("a\nb"));
}

TEST_CASE("buildUrl percent-encodes the path and applies the default port", "[RemoteCommand]") {
    RemoteTarget t;
    t.host = "example.com";
    const auto url = buildUrl(t, "dir with space/f#1.txt");
    REQUIRE(url);
    CHECK(*url == "ftp://example.com:21/dir%20with%20space/f%231.txt");

    t.protocol = RemoteProtocol::Sftp;
    CHECK(*buildUrl(t, "/x") == "sftp://example.com:22/x");

    t.host = "bad host";
    CHECK_FALSE(buildUrl(t, "/x"));
}

TEST_CASE("curl config escapes quotes and refuses newline injection", "[RemoteCommand]") {
    const auto ok = buildCurlConfig(RemoteProtocol::Ftps, "ftp://h:21/a", "bob", "p\"w\\d", "C:/tmp/a.txt", false);
    REQUIRE(ok);
    const QString text = QString::fromUtf8(*ok);
    CHECK(text.contains("ssl-reqd"));
    CHECK(text.contains("proto = \"=ftp\"")); // curl must never leave the FTP protocol
    CHECK(text.contains("user = \"bob:p\\\"w\\\\d\""));
    CHECK(text.contains("output = \"C:/tmp/a.txt\""));

    // A password carrying a newline could otherwise append e.g. "output = /some/system/file".
    CHECK_FALSE(buildCurlConfig(RemoteProtocol::Ftp, "ftp://h:21/a", "bob", "x\noutput = \"evil\"", "a", false));
    CHECK_FALSE(buildCurlConfig(RemoteProtocol::Ftp, "ftp://h:21/a", "bob", "x", "a\r\nb", true));
}

TEST_CASE("upload config uses upload-file; anonymous login when no user", "[RemoteCommand]") {
    const auto cfg = buildCurlConfig(RemoteProtocol::Ftp, "ftp://h:21/a", "", "", "local.bin", true);
    REQUIRE(cfg);
    const QString text = QString::fromUtf8(*cfg);
    CHECK(text.contains("upload-file = \"local.bin\""));
    CHECK(text.contains("anonymous"));
    CHECK_FALSE(text.contains("ssl-reqd"));
}

TEST_CASE("scp arguments are key-only, end options with --, and validate inputs", "[RemoteCommand]") {
    RemoteTarget t;
    t.protocol = RemoteProtocol::Sftp;
    t.host = "example.com";
    t.user = "alice";
    const auto args = buildScpArguments(t, "/srv/f.txt", "./f.txt", false);
    REQUIRE(args);
    CHECK(args->contains("BatchMode=yes"));
    const int dashdash = args->indexOf("--");
    REQUIRE(dashdash >= 0);
    CHECK(args->at(dashdash + 1) == "alice@example.com:/srv/f.txt");
    CHECK(args->at(dashdash + 2) == "./f.txt");

    const auto up = buildScpArguments(t, "/srv/f.txt", "./f.txt", true);
    REQUIRE(up);
    CHECK(up->at(up->indexOf("--") + 1) == "./f.txt");

    t.host = "-oProxyCommand=calc";
    CHECK_FALSE(buildScpArguments(t, "/x", "./x", false));
}
