// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QImageReader>
#include <QSet>
#include <QString>

namespace rc::ui {

/// True when a file with this extension can be decoded by the image plugins actually loaded.
///
/// QImageReader::supportedImageFormats() lists *format names* ("jpeg", "tiff"), not file
/// extensions -- so a plain comparison misses the everyday spellings "jpg", "jpe", "jfif" and "tif".
/// This adds those aliases (only when the corresponding format really is available).
inline bool isDecodableImageSuffix(const QString& suffix) {
    static const QSet<QString> known = [] {
        QSet<QString> set;
        for (const QByteArray& format : QImageReader::supportedImageFormats())
            set.insert(QString::fromLatin1(format).toLower());
        if (set.contains(QStringLiteral("jpeg"))) {
            set.insert(QStringLiteral("jpg"));
            set.insert(QStringLiteral("jpe"));
            set.insert(QStringLiteral("jfif"));
        }
        if (set.contains(QStringLiteral("tiff")))
            set.insert(QStringLiteral("tif"));
        return set;
    }();
    return known.contains(suffix.toLower());
}

} // namespace rc::ui
