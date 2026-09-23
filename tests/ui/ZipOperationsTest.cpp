// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/ZipOperations.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>

#include <catch2/catch_test_macros.hpp>

#include <private/qzipwriter_p.h>

using namespace rc::ui;

namespace {

/// QZipReader/QZipWriter and QApplication::processEvents() (used internally by
/// ZipOperations to keep the UI responsive during a real compress/extract) both need a
/// live QCoreApplication instance to exist -- same fixture pattern as CopyJobTest.
struct QtAppFixture {
    int argc = 1;
    char argv0[8] = "rc_test";
    char* argv[1] = { argv0 };
    QCoreApplication app{ argc, argv };
};

} // namespace

TEST_CASE("compressToZip and extractZip round-trip a directory tree byte-for-byte", "[ZipOperations]") {
    QtAppFixture fixture;

    QTemporaryDir sourceDir;
    QTemporaryDir workDir;
    REQUIRE(sourceDir.isValid());
    REQUIRE(workDir.isValid());

    QDir source(sourceDir.path());
    REQUIRE(source.mkdir("sub"));
    { QFile f(source.filePath("a.txt")); f.open(QIODevice::WriteOnly); f.write("hello"); }
    { QFile f(source.filePath("sub/b.txt")); f.open(QIODevice::WriteOnly); f.write("world"); }

    const QString zipPath = QDir(workDir.path()).filePath("out.zip");
    QString error;
    REQUIRE(compressToZip(zipPath, { source.filePath("a.txt"), source.filePath("sub") }, 6, &error));
    REQUIRE(QFile::exists(zipPath));

    const QString destDir = QDir(workDir.path()).filePath("extracted");
    REQUIRE(extractZip(zipPath, destDir, &error));

    QFile a(QDir(destDir).filePath("a.txt"));
    REQUIRE(a.open(QIODevice::ReadOnly));
    REQUIRE(a.readAll() == QByteArrayLiteral("hello"));

    QFile b(QDir(destDir).filePath("sub/b.txt"));
    REQUIRE(b.open(QIODevice::ReadOnly));
    REQUIRE(b.readAll() == QByteArrayLiteral("world"));
}

TEST_CASE("extractZip refuses a Zip-Slip entry and writes nothing outside destDir", "[ZipOperations][ZipSlip]") {
    QtAppFixture fixture;

    QTemporaryDir workDir;
    REQUIRE(workDir.isValid());

    const QString zipPath = QDir(workDir.path()).filePath("evil.zip");
    {
        // Craft the malicious archive directly with QZipWriter -- addFile() takes any
        // string as the entry name, with no path validation of its own. QZipWriter does
        // strip an obvious *leading* "../", "..\\", or "/" on the way in (verified
        // empirically), but an embedded traversal survives untouched -- exactly the gap
        // isSafeExtractionPath() (used inside extractZip()) exists to close.
        QZipWriter writer(zipPath);
        writer.addFile(QStringLiteral("sub/../../outside.txt"), QByteArrayLiteral("pwned"));
        writer.close();
    }
    REQUIRE(QFile::exists(zipPath));

    const QString destDir = QDir(workDir.path()).filePath("extracted");
    QString error;
    REQUIRE_FALSE(extractZip(zipPath, destDir, &error));
    REQUIRE_FALSE(error.isEmpty());

    // Nothing should have escaped into workDir's root (one level above destDir).
    REQUIRE_FALSE(QFile::exists(QDir(workDir.path()).filePath("outside.txt")));
}
