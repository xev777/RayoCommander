// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/ImageFormats.h"

#include <QCoreApplication>
#include <QDebug>

#include <catch2/catch_test_macros.hpp>

using namespace rc::ui;

TEST_CASE("Everyday image extensions are recognised via format aliases", "[ImageFormats]") {
    int argc = 1;
    char argv0[8] = "rc_test";
    char* argv[1] = { argv0 };
    QCoreApplication app{ argc, argv };

    QStringList formats;
    for (const QByteArray& f : QImageReader::supportedImageFormats())
        formats << QString::fromLatin1(f);
    INFO("formats: " << formats.join(",").toStdString());

    // png/bmp/gif are built into QtGui; jpeg ships as a plugin, so the aliases are only
    // required when that format is actually present.
    CHECK(isDecodableImageSuffix("png"));
    CHECK(isDecodableImageSuffix("BMP"));
    CHECK_FALSE(isDecodableImageSuffix("txt"));
    CHECK_FALSE(isDecodableImageSuffix("exe"));
    if (formats.contains("jpeg")) {
        CHECK(isDecodableImageSuffix("jpg"));
        CHECK(isDecodableImageSuffix("JPG"));
    }
    if (formats.contains("tiff"))
        CHECK(isDecodableImageSuffix("tif"));
}
