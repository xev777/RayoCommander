// SPDX-License-Identifier: GPL-3.0-or-later
#include "operations/ArchiveCreate.h"

#include <catch2/catch_test_macros.hpp>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QProcess>
#include <QTemporaryDir>

using namespace rc::operations;

TEST_CASE("tar arguments never let a file name act as an option", "[ArchiveCreate]") {
    const QStringList args = tarCreateArgs(ArchiveFormat::TarGz, "out.tar.gz", "C:/data", {"a.txt", "-oops.txt"});
    CHECK(args.contains("./-oops.txt"));
    CHECK_FALSE(args.contains("-oops.txt"));
    CHECK(tarCreateArgs(ArchiveFormat::TarGz, "o.tar.gz", "C:/d", {"@evil.tar"}).contains("./@evil.tar"));
    CHECK(args.contains("-czf"));
    const QStringList sevenZip = tarCreateArgs(ArchiveFormat::SevenZip, "out.7z", "C:/data", {"a.txt"});
    CHECK(sevenZip.contains("7zip"));
    CHECK(archiveExtension(ArchiveFormat::SevenZip) == ".7z");
    CHECK(archiveExtension(ArchiveFormat::TarGz) == ".tar.gz");
}

TEST_CASE("the system tar really writes both formats and can list them back", "[ArchiveCreate]") {
#ifdef Q_OS_WIN
    const QString tar = qEnvironmentVariable("SystemRoot", "C:/Windows") + "/System32/tar.exe";
#else
    const QString tar = "/usr/bin/tar";
#endif
    if (!QFile::exists(tar))
        SKIP("no system tar");
    int argc = 1;
    char argv0[8] = "rc_test";
    char* argv[1] = { argv0 };
    QCoreApplication app{ argc, argv };

    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    QFile f(dir.filePath("hello.txt"));
    REQUIRE(f.open(QIODevice::WriteOnly));
    f.write("hello");
    f.close();

    // GNU tar (Linux) cannot write 7z; bsdtar (Windows, macOS) can. The app only offers 7z where tar supports it.
    QProcess probe;
    probe.start(tar, {"--version"});
    probe.waitForFinished(5000);
    const bool gnuTar = probe.readAllStandardOutput().contains("GNU tar");

    for (ArchiveFormat format : {ArchiveFormat::SevenZip, ArchiveFormat::TarGz}) {
        if (gnuTar && format == ArchiveFormat::SevenZip)
            continue;
        const QString out = dir.filePath("packed" + archiveExtension(format));
        QProcess make;
        make.start(tar, tarCreateArgs(format, out, dir.path(), {"hello.txt"}));
        REQUIRE(make.waitForFinished(20000));
        INFO(make.readAllStandardError().toStdString());
        REQUIRE(make.exitCode() == 0);
        REQUIRE(QFile::exists(out));

        QProcess list;
        list.start(tar, {"-tf", out});
        REQUIRE(list.waitForFinished(20000));
        CHECK(list.readAllStandardOutput().contains("hello.txt"));
    }
}
