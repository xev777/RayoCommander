// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>

namespace rc::filesystem {

/// The handful of tags that are useful for naming music files.
struct AudioTags {
    QString title;
    QString artist;
    QString album;
    QString track; ///< "3" (the "/12" of "3/12" is dropped)
    QString year;  ///< four digits
    bool any() const { return !title.isEmpty() || !artist.isEmpty() || !album.isEmpty() || !track.isEmpty() || !year.isEmpty(); }
};

/// Reads ID3 tags from an MP3: ID3v2.2, v2.3 and v2.4 at the start of the file, with ID3v1 (last 128
/// bytes) as the fallback for what v2 lacks. Only reads the tag area (never the whole file) and never
/// throws; an unreadable or untagged file gives empty tags.
AudioTags readAudioTags(const QString& path);

/// Parses the tags out of the first bytes of a file (and, optionally, its last 128). Exposed for tests.
AudioTags parseAudioTags(const QByteArray& head, const QByteArray& tail128);

/// Fills a name template: [Pista]/[Track] (two digits), [Artista]/[Artist], [Título]/[Title],
/// [Álbum]/[Album], [Año]/[Year]. Characters Windows forbids in file names are replaced by "_" in the
/// values. `*missing` is set when a token used by the template had no value in the tags.
QString applyNameTemplate(const QString& pattern, const AudioTags& tags, bool* missing = nullptr);

} // namespace rc::filesystem
