// SPDX-License-Identifier: GPL-3.0-or-later
#include "filesystem/AudioTags.h"

#include <QFile>
#include <QStringDecoder>

namespace rc::filesystem {

namespace {

constexpr qint64 kMaxTagBytes = 4 * 1024 * 1024; // a tag bigger than this is album art or garbage: not read

quint32 synchsafe(const QByteArray& b, int pos) {
    return (quint32(quint8(b[pos])) << 21) | (quint32(quint8(b[pos + 1])) << 14) | (quint32(quint8(b[pos + 2])) << 7) |
           quint32(quint8(b[pos + 3]));
}

quint32 bigEndian(const QByteArray& b, int pos, int bytes) {
    quint32 v = 0;
    for (int i = 0; i < bytes; ++i)
        v = (v << 8) | quint8(b[pos + i]);
    return v;
}

/// Text of an ID3 text frame: first byte is the encoding.
QString decodeText(const QByteArray& data) {
    if (data.isEmpty())
        return {};
    const quint8 encoding = quint8(data[0]);
    const QByteArray body = data.mid(1);
    QString text;
    switch (encoding) {
    case 1: { // UTF-16 with BOM
        QStringDecoder dec(QStringDecoder::Utf16);
        text = dec(body);
        break;
    }
    case 2: { // UTF-16BE, no BOM
        QStringDecoder dec(QStringDecoder::Utf16BE);
        text = dec(body);
        break;
    }
    case 3:
        text = QString::fromUtf8(body);
        break;
    default:
        text = QString::fromLatin1(body);
        break;
    }
    const qsizetype nul = text.indexOf(QChar(0));
    if (nul >= 0)
        text.truncate(nul); // only the first value of a multi-valued frame
    return text.trimmed();
}

QString latin1Field(const QByteArray& b, int pos, int len) {
    QByteArray raw = b.mid(pos, len);
    const int nul = raw.indexOf('\0');
    if (nul >= 0)
        raw.truncate(nul);
    return QString::fromLatin1(raw).trimmed();
}

void parseV2(const QByteArray& head, AudioTags& tags) {
    if (head.size() < 10 || !head.startsWith("ID3"))
        return;
    const int major = quint8(head[3]);
    if (major < 2 || major > 4)
        return;
    const quint8 flags = quint8(head[5]);
    qint64 tagSize = synchsafe(head, 6);
    if (tagSize <= 0 || tagSize > kMaxTagBytes)
        return;
    const qint64 end = qMin<qint64>(10 + tagSize, head.size());
    int pos = 10;
    if (major >= 3 && (flags & 0x40) && pos + 4 <= end) { // extended header: skip it
        const qint64 ext = major == 4 ? qint64(synchsafe(head, pos)) : qint64(bigEndian(head, pos, 4)) + 4;
        if (ext < 4 || ext > end - pos)
            return; // a corrupt or hostile size must never move `pos` backwards or past the tag
        pos += int(ext);
    }
    const int idLen = major == 2 ? 3 : 4;
    const int headerLen = major == 2 ? 6 : 10;
    while (pos + headerLen <= end) {
        const QByteArray id = head.mid(pos, idLen);
        if (id[0] == '\0')
            break; // padding
        quint32 size = 0;
        if (major == 2)
            size = bigEndian(head, pos + 3, 3);
        else if (major == 3)
            size = bigEndian(head, pos + 4, 4);
        else
            size = synchsafe(head, pos + 4);
        const int bodyStart = pos + headerLen;
        if (size == 0 || bodyStart + qint64(size) > end)
            break;
        const QByteArray body = head.mid(bodyStart, int(size));
        const QString text = (id == "TIT2" || id == "TT2" || id == "TPE1" || id == "TP1" || id == "TALB" || id == "TAL" ||
                              id == "TRCK" || id == "TRK" || id == "TYER" || id == "TYE" || id == "TDRC")
                                 ? decodeText(body)
                                 : QString();
        if (!text.isEmpty()) {
            if (id == "TIT2" || id == "TT2")
                tags.title = text;
            else if (id == "TPE1" || id == "TP1")
                tags.artist = text;
            else if (id == "TALB" || id == "TAL")
                tags.album = text;
            else if (id == "TRCK" || id == "TRK")
                tags.track = text.section(QLatin1Char('/'), 0, 0).trimmed();
            else if (tags.year.isEmpty())
                tags.year = text.left(4);
        }
        pos = bodyStart + int(size);
    }
}

void parseV1(const QByteArray& tail, AudioTags& tags) {
    if (tail.size() < 128 || !tail.mid(tail.size() - 128, 3).startsWith("TAG"))
        return;
    const QByteArray v1 = tail.right(128);
    const auto fill = [](QString& field, const QString& value) {
        if (field.isEmpty())
            field = value;
    };
    fill(tags.title, latin1Field(v1, 3, 30));
    fill(tags.artist, latin1Field(v1, 33, 30));
    fill(tags.album, latin1Field(v1, 63, 30));
    fill(tags.year, latin1Field(v1, 93, 4));
    if (v1[125] == '\0' && v1[126] != '\0')
        fill(tags.track, QString::number(quint8(v1[126])));
}

QString cleanForFileName(QString value) {
    for (QChar& c : value) {
        if (c.unicode() < 32 || QStringLiteral("\\/:*?\"<>|").contains(c))
            c = QLatin1Char('_');
    }
    value = value.trimmed();
    while (value.endsWith(QLatin1Char('.')) || value.endsWith(QLatin1Char(' ')))
        value.chop(1);
    return value.left(120);
}

} // namespace

AudioTags parseAudioTags(const QByteArray& head, const QByteArray& tail128) {
    AudioTags tags;
    parseV2(head, tags);
    parseV1(tail128, tags);
    return tags;
}

AudioTags readAudioTags(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    QByteArray head = file.read(10);
    if (head.startsWith("ID3") && head.size() == 10) {
        const qint64 size = synchsafe(head, 6);
        if (size > 0 && size <= kMaxTagBytes)
            head += file.read(size);
    }
    QByteArray tail;
    if (file.size() >= 128 && file.seek(file.size() - 128))
        tail = file.read(128);
    return parseAudioTags(head, tail);
}

QString applyNameTemplate(const QString& pattern, const AudioTags& tags, bool* missing) {
    struct Token {
        const char* names[2];
        QString value;
    };
    QString track = tags.track;
    bool numeric = false;
    const int n = track.toInt(&numeric);
    if (numeric && n >= 0)
        track = QStringLiteral("%1").arg(n, 2, 10, QLatin1Char('0'));
    const Token tokens[] = {
        {{"Pista", "Track"}, track},
        {{"Artista", "Artist"}, tags.artist},
        {{"Título", "Title"}, tags.title},
        {{"Álbum", "Album"}, tags.album},
        {{"Año", "Year"}, tags.year},
    };
    QString out = pattern;
    bool lacking = false;
    for (const Token& token : tokens) {
        for (const char* name : token.names) {
            const QString key = QStringLiteral("[") + QString::fromUtf8(name) + QStringLiteral("]");
            if (!out.contains(key, Qt::CaseInsensitive))
                continue;
            if (token.value.isEmpty())
                lacking = true;
            out.replace(key, cleanForFileName(token.value), Qt::CaseInsensitive);
        }
    }
    if (missing)
        *missing = lacking;
    return out;
}

} // namespace rc::filesystem
