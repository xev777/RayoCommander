// SPDX-License-Identifier: GPL-3.0-or-later
#include "filesystem/AudioTags.h"

#include <catch2/catch_test_macros.hpp>

#include <QByteArray>

using namespace rc::filesystem;

namespace {
QByteArray synchsafeBytes(quint32 v) {
    QByteArray b(4, 0);
    b[0] = char((v >> 21) & 0x7F);
    b[1] = char((v >> 14) & 0x7F);
    b[2] = char((v >> 7) & 0x7F);
    b[3] = char(v & 0x7F);
    return b;
}

QByteArray beBytes(quint32 v) {
    QByteArray b(4, 0);
    b[0] = char((v >> 24) & 0xFF);
    b[1] = char((v >> 16) & 0xFF);
    b[2] = char((v >> 8) & 0xFF);
    b[3] = char(v & 0xFF);
    return b;
}

QByteArray v23Frame(const char* id, const QByteArray& textUtf8, char encoding = 3) {
    QByteArray body = QByteArray(1, encoding) + textUtf8;
    return QByteArray(id) + beBytes(body.size()) + QByteArray(2, 0) + body;
}

QByteArray v23Tag(const QByteArray& frames) {
    return QByteArray("ID3") + QByteArray("\x03\x00", 2) + QByteArray(1, 0) + synchsafeBytes(frames.size()) + frames;
}
} // namespace

TEST_CASE("ID3v2.3 text frames are read, including UTF-8 and the track number", "[AudioTags]") {
    const QByteArray tag = v23Tag(v23Frame("TIT2", "Eterne") + v23Frame("TPE1", "Sinisthra") +
                                  v23Frame("TALB", QByteArray::fromStdString("Las Tropas del Metal")) +
                                  v23Frame("TRCK", "3/12") + v23Frame("TYER", "2007"));
    const AudioTags t = parseAudioTags(tag, {});
    CHECK(t.title == "Eterne");
    CHECK(t.artist == "Sinisthra");
    CHECK(t.album == "Las Tropas del Metal");
    CHECK(t.track == "3");
    CHECK(t.year == "2007");
}

TEST_CASE("ID3v1 is the fallback for what v2 does not have", "[AudioTags]") {
    QByteArray v1(128, 0);
    v1.replace(0, 3, "TAG");
    v1.replace(3, 4, "Song");
    v1.replace(33, 6, "Artist");
    v1.replace(93, 4, "1999");
    v1[125] = 0;
    v1[126] = 7;
    const AudioTags t = parseAudioTags({}, v1);
    CHECK(t.title == "Song");
    CHECK(t.artist == "Artist");
    CHECK(t.year == "1999");
    CHECK(t.track == "7");

    // v2 wins where it has a value
    const AudioTags both = parseAudioTags(v23Tag(v23Frame("TIT2", "From v2")), v1);
    CHECK(both.title == "From v2");
    CHECK(both.artist == "Artist");
}

TEST_CASE("garbage and oversized tags give empty tags and never crash", "[AudioTags]") {
    CHECK_FALSE(parseAudioTags("not a tag at all", {}).any());
    CHECK_FALSE(parseAudioTags(QByteArray("ID3\x03\x00\x00", 6) + synchsafeBytes(0x0FFFFFFF), {}).any());
    // frame that claims to be larger than the tag
    QByteArray frame = QByteArray("TIT2") + beBytes(5000) + QByteArray(2, 0) + "xx";
    CHECK_FALSE(parseAudioTags(v23Tag(frame), {}).any());
}

TEST_CASE("name templates fill tokens in both languages and flag missing values", "[AudioTags]") {
    AudioTags t;
    t.title = "Eterne";
    t.artist = "Sin/isthra"; // a slash must not survive into a file name
    t.track = "3";
    bool missing = true;
    CHECK(applyNameTemplate("[Pista] - [Artista] - [Título]", t, &missing) == "03 - Sin_isthra - Eterne");
    CHECK_FALSE(missing);
    CHECK(applyNameTemplate("[track] [TITLE]", t) == "03 Eterne");
    applyNameTemplate("[Pista] [Álbum]", t, &missing);
    CHECK(missing);
}

TEST_CASE("a hostile extended-header size cannot move the parser out of the tag", "[AudioTags]") {
    // ID3v2.3, extended-header flag set, extended size 0xFFFFFFF0: the old code wrapped `pos` negative and read out of bounds.
    QByteArray head = QByteArray("ID3") + char(3) + char(0) + char(0x40) + synchsafeBytes(100);
    head += beBytes(0xFFFFFFF0u);
    head += QByteArray(100, 'A');
    const AudioTags tags = parseAudioTags(head, QByteArray());
    CHECK(tags.title.isEmpty());
    CHECK(tags.artist.isEmpty());
}
