// SPDX-License-Identifier: GPL-3.0-or-later
#include "share/ShareTransfer.h"
#include "filesystem/PathUtils.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStack>

namespace rc::share {

namespace {

bool isReservedDeviceName(const QString& component) {
    // "CON", "con.txt", "Com1.tar.gz" are all the device on Windows.
    const QString stem = component.section(QLatin1Char('.'), 0, 0).toUpper();
    static const QStringList fixed = { QStringLiteral("CON"), QStringLiteral("PRN"), QStringLiteral("AUX"),
                                       QStringLiteral("NUL") };
    if (fixed.contains(stem))
        return true;
    if (stem.size() == 4 && (stem.startsWith(QLatin1String("COM")) || stem.startsWith(QLatin1String("LPT"))) &&
        stem.at(3) >= QLatin1Char('1') && stem.at(3) <= QLatin1Char('9'))
        return true;
    return false;
}

} // namespace

bool isSafeRelativePath(const QString& relPath) {
    if (relPath.isEmpty() || relPath.size() > 1024)
        return false;
    if (relPath.startsWith(QLatin1Char('/')) || relPath.contains(QLatin1Char('\\')) || relPath.contains(QLatin1Char(':')))
        return false;
    for (const QChar c : relPath) {
        if (c.unicode() < 0x20 || c.unicode() == 0x7f)
            return false;
    }
    const QStringList parts = relPath.split(QLatin1Char('/'));
    for (const QString& part : parts) {
        if (part.isEmpty() || part == QLatin1String(".") || part == QLatin1String("..") || part.size() > 255)
            return false;
        if (part.endsWith(QLatin1Char('.')) || part.endsWith(QLatin1Char(' ')))
            return false;
        if (isReservedDeviceName(part))
            return false;
    }
    return filesystem::isSafeExtractionPath(QStringLiteral("/safe-root"), relPath);
}

QVector<ShareFile> expandPaths(const QStringList& paths, QString* error) {
    QVector<ShareFile> files;
    const auto fail = [&](const QString& message) {
        if (error)
            *error = message;
        return QVector<ShareFile>();
    };

    for (const QString& rawPath : paths) {
        const QFileInfo info(rawPath);
        if (info.isDir() && !filesystem::isSymlinkOrJunction(info.absoluteFilePath())) {
            QStack<QPair<QString, QString>> pending; // (absolute dir, relative dir)
            pending.push({ info.absoluteFilePath(), info.fileName() });
            while (!pending.isEmpty()) {
                const auto [absDir, relDir] = pending.pop();
                const auto entries = QDir(absDir).entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot);
                for (const QFileInfo& entry : entries) {
                    const QString rel = relDir + QLatin1Char('/') + entry.fileName();
                    if (entry.isDir()) {
                        if (!filesystem::isSymlinkOrJunction(entry.absoluteFilePath()))
                            pending.push({ entry.absoluteFilePath(), rel });
                    } else if (entry.isFile() && !filesystem::isSymlinkOrJunction(entry.absoluteFilePath())) {
                        files.push_back({ rel, entry.size(), entry.absoluteFilePath() });
                    }
                    if (files.size() > kMaxFilesPerOffer)
                        return fail(QObject::tr("Demasiados archivos (máximo %1 por envío); comprímelos en un ZIP.")
                                        .arg(kMaxFilesPerOffer));
                }
            }
        } else if (info.isFile() && !filesystem::isSymlinkOrJunction(info.absoluteFilePath())) {
            files.push_back({ info.fileName(), info.size(), info.absoluteFilePath() });
        }
        if (files.size() > kMaxFilesPerOffer)
            return fail(QObject::tr("Demasiados archivos (máximo %1 por envío); comprímelos en un ZIP.").arg(kMaxFilesPerOffer));
    }

    if (files.isEmpty())
        return fail(QObject::tr("No hay archivos que enviar."));
    for (const ShareFile& file : files) {
        if (!isSafeRelativePath(file.relPath))
            return fail(QObject::tr("El nombre «%1» no se puede enviar a otro equipo.").arg(file.relPath));
    }
    return files;
}

QByteArray encodeOffer(const QVector<ShareFile>& files) {
    QJsonArray array;
    for (const ShareFile& file : files)
        array.append(QJsonObject{ { QStringLiteral("p"), file.relPath }, { QStringLiteral("s"), double(file.size) } });
    return QJsonDocument(QJsonObject{ { QStringLiteral("files"), array } }).toJson(QJsonDocument::Compact);
}

bool decodeOffer(const QByteArray& payload, QVector<ShareFile>* files, qint64* totalBytes, QString* error) {
    const auto fail = [&](const QString& message) {
        if (error)
            *error = message;
        return false;
    };
    const QJsonDocument doc = QJsonDocument::fromJson(payload);
    if (!doc.isObject())
        return fail(QObject::tr("Oferta no válida"));
    const QJsonArray array = doc.object().value(QStringLiteral("files")).toArray();
    if (array.isEmpty())
        return fail(QObject::tr("La oferta no contiene archivos"));
    if (array.size() > kMaxFilesPerOffer)
        return fail(QObject::tr("La oferta tiene demasiados archivos"));

    QVector<ShareFile> parsed;
    qint64 total = 0;
    for (const QJsonValue& value : array) {
        const QJsonObject obj = value.toObject();
        ShareFile file;
        file.relPath = obj.value(QStringLiteral("p")).toString();
        const double size = obj.value(QStringLiteral("s")).toDouble(-1);
        if (size < 0 || size > 1e15)
            return fail(QObject::tr("Tamaño de archivo no válido"));
        file.size = static_cast<qint64>(size);
        if (!isSafeRelativePath(file.relPath))
            return fail(QObject::tr("Ruta no segura en la oferta: «%1»").arg(file.relPath));
        total += file.size;
        parsed.push_back(file);
    }
    if (files)
        *files = parsed;
    if (totalBytes)
        *totalBytes = total;
    return true;
}

QString nonCollidingPath(const QString& base) {
    if (!QFileInfo::exists(base))
        return base;
    const QFileInfo info(base);
    const QString dir = info.absolutePath();
    const QString name = info.completeBaseName();
    const QString ext = info.suffix();
    for (int n = 2;; ++n) {
        const QString candidate = ext.isEmpty() ? QStringLiteral("%1/%2 (%3)").arg(dir, name).arg(n)
                                                : QStringLiteral("%1/%2 (%3).%4").arg(dir, name).arg(n).arg(ext);
        if (!QFileInfo::exists(candidate))
            return candidate;
    }
}

} // namespace rc::share
