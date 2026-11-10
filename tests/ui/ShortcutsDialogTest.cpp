// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/ShortcutsDialog.h"

#include <QApplication>
#include <QKeySequenceEdit>
#include <catch2/catch_test_macros.hpp>

using namespace rc::ui;
using rc::core::CommandId;

namespace {
struct Fixture {
    int argc = 1;
    char argv0[8] = "rc_test";
    char* argv[1] = { argv0 };
    Fixture() {
        qputenv("QT_QPA_PLATFORM", "offscreen");
        app = new QApplication(argc, argv);
    }
    ~Fixture() { delete app; }
    QApplication* app = nullptr;
};

QVector<CommandPaletteEntry> commands() {
    return { {CommandId::QuickView, "Vista rápida", {}}, {CommandId::SyncDirectories, "Sincronizar", {}} };
}
} // namespace

TEST_CASE("the shortcuts dialog reports only real changes", "[ShortcutsDialog]") {
    Fixture f;
    ShortcutsDialog dialog(commands(), {});
    CHECK(dialog.remaps().isEmpty());
    CHECK(dialog.findConflict().isEmpty());

    const auto edits = dialog.findChildren<QKeySequenceEdit*>();
    REQUIRE(edits.size() == 2);
    // the first row is whichever binding comes first in the table; give it a free key
    edits.first()->setKeySequence(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_F9));
    CHECK(dialog.remaps().size() == 1);
    CHECK(dialog.findConflict().isEmpty());
}

TEST_CASE("two commands on one key, or a bare letter, are refused", "[ShortcutsDialog]") {
    Fixture f;
    ShortcutsDialog dialog(commands(), {});
    const auto edits = dialog.findChildren<QKeySequenceEdit*>();
    REQUIRE(edits.size() == 2);

    edits[0]->setKeySequence(edits[1]->keySequence()); // same key on both
    CHECK_FALSE(dialog.findConflict().isEmpty());

    edits[0]->setKeySequence(QKeySequence(Qt::Key_A)); // would break type-ahead
    CHECK_FALSE(dialog.findConflict().isEmpty());

    edits[0]->setKeySequence(QKeySequence(Qt::Key_F5)); // F5 belongs to Copy (not listed here): a fixed key
    CHECK_FALSE(dialog.findConflict().isEmpty());
}
