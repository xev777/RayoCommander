// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/ZipOperations.h"
#include "filesystem/PathUtils.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QObject>

#include <private/qzipreader_p.h>
#include <private/qzipwriter_p.h>

namespace rc::ui {

namespace {

// Defends against a "zip bomb" (an archive whose entries claim, or decompress to, a
// wildly disproportionate amount of data) filling the disk during extraction. Checked
// against each entry's own declared uncompressed size before writing it, and against a
// running total across the whole archive -- generous enough for any legitimate archive,
// but bounded instead of trusting the zip's header claims unconditionally.
constexpr qint64 kMaxSingleEntryBytes = 10LL * 1024 * 1024 * 1024; // 10 GiB
constexpr qint64 kMaxTotalExtractedBytes = 50LL * 1024 * 1024 * 1024; // 50 GiB

struct ZipEntryToWrite {
    QString absolutePath; // empty for a directory-only marker
    QString archiveName;
    bool isDir = false;
};

// Walks `absolutePath` (a file or a directory tree) and appends one ZipEntryToWrite per
// file/directory found -- a separate pass from actually writing them, so the caller
// knows the total count upfront and can report real progress instead of an indeterminate
// spinner.
void collectZipEntries(const QString& absolutePath, const QString& archiveName, QVector<ZipEntryToWrite>& out) {
    const QFileInfo info(absolutePath);

    if (info.isDir() && !filesystem::isSymlinkOrJunction(absolutePath)) {
        out.push_back({ QString(), archiveName, true });
        const auto children = QDir(absolutePath).entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot);
        for (const QFileInfo& child : children)
            collectZipEntries(child.absoluteFilePath(), archiveName + QLatin1Char('/') + child.fileName(), out);
    } else if (info.isFile()) {
        out.push_back({ absolutePath, archiveName, false });
    }
    // Anything else (vanished/inaccessible/symlink) is silently skipped, same policy
    // CopyJob::enumerate() uses.
}

} // namespace

bool compressToZip(const QString& zipPath, const QVector<QString>& sourcePaths, int compressionLevel,
                    QString* errorMessage, const ZipProgressCallback& onProgress) {
    QVector<ZipEntryToWrite> toWrite;
    for (const QString& path : sourcePaths)
        collectZipEntries(path, QFileInfo(path).fileName(), toWrite);

    QZipWriter writer(zipPath);
    writer.setCompressionPolicy(compressionLevel > 0 ? QZipWriter::AlwaysCompress : QZipWriter::NeverCompress);

    if (!writer.isWritable()) {
        if (errorMessage)
            *errorMessage = QObject::tr("No se pudo crear el archivo ZIP.");
        return false;
    }

    for (int i = 0; i < toWrite.size(); ++i) {
        const ZipEntryToWrite& entry = toWrite[i];
        if (entry.isDir) {
            writer.addDirectory(entry.archiveName);
        } else {
            QFile file(entry.absolutePath);
            if (file.open(QIODevice::ReadOnly))
                writer.addFile(entry.archiveName, &file);
        }

        QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
        if (onProgress && !onProgress(i + 1, toWrite.size())) {
            writer.close();
            if (errorMessage)
                errorMessage->clear();
            return false;
        }
    }

    writer.close();
    if (writer.status() != QZipWriter::NoError) {
        if (errorMessage)
            *errorMessage = QObject::tr("Ocurrió un error al escribir el archivo ZIP.");
        return false;
    }
    return true;
}

bool extractZip(const QString& zipPath, const QString& destDir, QString* errorMessage,
                 const ZipProgressCallback& onProgress) {
    QZipReader reader(zipPath);
    if (!reader.isReadable()) {
        if (errorMessage)
            *errorMessage = QObject::tr("No se pudo abrir el archivo ZIP.");
        return false;
    }

    QDir().mkpath(destDir);

    const auto entries = reader.fileInfoList();
    qint64 totalExtractedBytes = 0;
    for (int i = 0; i < entries.size(); ++i) {
        const auto& entry = entries[i];
        if (entry.isSymLink)
            continue; // never recreate a symlink from an archive -- see header comment

        if (!filesystem::isSafeExtractionPath(destDir, entry.filePath)) {
            if (errorMessage) {
                *errorMessage =
                    QObject::tr("El ZIP contiene una ruta no segura (\"%1\"); extracción cancelada.")
                        .arg(entry.filePath);
            }
            return false;
        }

        if (entry.isFile
            && (entry.size > kMaxSingleEntryBytes || totalExtractedBytes + entry.size > kMaxTotalExtractedBytes)) {
            if (errorMessage) {
                *errorMessage = QObject::tr("El ZIP declara un tamaño irreal para \"%1\" (posible \"zip bomb\"); "
                                             "extracción cancelada.")
                                     .arg(entry.filePath);
            }
            return false;
        }

        const QString outPath = QDir(destDir).filePath(entry.filePath);
        if (entry.isDir) {
            QDir().mkpath(outPath);
        } else if (entry.isFile) {
            QDir().mkpath(QFileInfo(outPath).absolutePath());
            QFile out(outPath);
            if (!out.open(QIODevice::WriteOnly)) {
                if (errorMessage)
                    *errorMessage = QObject::tr("No se pudo crear \"%1\".").arg(entry.filePath);
                return false;
            }
            const QByteArray data = reader.fileData(entry.filePath);
            out.write(data);
            totalExtractedBytes += data.size();
        }

        QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
        if (onProgress && !onProgress(i + 1, entries.size())) {
            if (errorMessage)
                errorMessage->clear();
            return false;
        }
    }

    reader.close();
    return true;
}

} // namespace rc::ui
