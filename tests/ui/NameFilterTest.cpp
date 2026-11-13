// SPDX-License-Identifier: GPL-3.0-or-later
// The quick filter (Ctrl+F) hides rows by name, and what is hidden can never be marked.
#include "ui/PanelTableModel.h"

#include <catch2/catch_test_macros.hpp>

#include <QDir>
#include <QFile>
#include <QTemporaryDir>

using namespace rc::ui;

namespace {
int rowOf(PanelTableModel& model, const QString& name) {
    for (int r = 0; r < model.rowCount(); ++r)
        if (model.entryAt(r).name == name)
            return r;
    return -1;
}
} // namespace

TEST_CASE("the name filter hides rows, supports wildcards and blocks marking hidden rows", "[NameFilter]") {
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    for (const char* n : {"Song One.mp3", "song two.MP3", "notes.txt", "photo.jpg"}) {
        QFile f(dir.filePath(n));
        REQUIRE(f.open(QIODevice::WriteOnly));
    }
    PanelTableModel model;
    REQUIRE(model.reload(dir.path()));

    model.setNameFilter("song");
    CHECK_FALSE(model.isFilteredOut(rowOf(model, "Song One.mp3")));
    CHECK_FALSE(model.isFilteredOut(rowOf(model, "song two.MP3")));
    CHECK(model.isFilteredOut(rowOf(model, "notes.txt")));

    model.setNameFilter("*.txt");
    CHECK_FALSE(model.isFilteredOut(rowOf(model, "notes.txt")));
    CHECK(model.isFilteredOut(rowOf(model, "photo.jpg")));

    // hidden rows can never be marked, and marking a row that then gets hidden unmarks it
    model.setNameFilter("");
    const int photo = rowOf(model, "photo.jpg");
    model.setMarked(photo, true);
    REQUIRE(model.isMarked(photo));
    model.setNameFilter("song");
    CHECK_FALSE(model.isMarked(photo));
    model.setMarked(photo, true);
    CHECK_FALSE(model.isMarked(photo));

    model.setNameFilter("");
    CHECK_FALSE(model.isFilteredOut(photo));
}
