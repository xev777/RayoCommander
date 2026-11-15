// SPDX-License-Identifier: GPL-3.0-or-later
#include "operations/UndoManager.h"

#include <catch2/catch_test_macros.hpp>

using namespace rc::operations;

TEST_CASE("UndoManager pops actions most-recent-first", "[UndoManager]") {
    UndoManager manager;
    REQUIRE_FALSE(manager.canUndo());

    manager.push({ UndoActionKind::CreateDirectory, { { QStringLiteral("/a"), QString() } }, QStringLiteral("a") });
    manager.push({ UndoActionKind::CreateDirectory, { { QStringLiteral("/b"), QString() } }, QStringLiteral("b") });
    REQUIRE(manager.canUndo());

    const auto second = manager.popForUndo();
    REQUIRE(second.has_value());
    REQUIRE(second->description == QStringLiteral("b"));
    REQUIRE(manager.canUndo());

    const auto first = manager.popForUndo();
    REQUIRE(first.has_value());
    REQUIRE(first->description == QStringLiteral("a"));
    REQUIRE_FALSE(manager.canUndo());

    REQUIRE_FALSE(manager.popForUndo().has_value());
}

TEST_CASE("UndoManager drops the oldest action once past its depth cap", "[UndoManager]") {
    UndoManager manager;
    for (int i = 0; i < 125; ++i) {
        manager.push({ UndoActionKind::CreateDirectory, { { QString::number(i), QString() } },
                       QString::number(i) });
    }

    // Only the most recent 100 survive; the oldest 25 (0-24) were evicted.
    int count = 0;
    QString last;
    while (const auto action = manager.popForUndo()) {
        last = action->description;
        ++count;
    }
    REQUIRE(count == 100);
    REQUIRE(last == QStringLiteral("25")); // the oldest surviving entry, popped last
}

TEST_CASE("UndoManager redo works only for fully undone renames and moves, and a new action clears it", "[UndoManager]") {
    UndoManager manager;
    REQUIRE_FALSE(manager.canRedo());
    REQUIRE(UndoManager::isRedoable(UndoActionKind::Rename));
    REQUIRE(UndoManager::isRedoable(UndoActionKind::Move));
    REQUIRE_FALSE(UndoManager::isRedoable(UndoActionKind::Copy));
    REQUIRE_FALSE(UndoManager::isRedoable(UndoActionKind::Delete));
    REQUIRE_FALSE(UndoManager::isRedoable(UndoActionKind::CreateDirectory));

    manager.push({ UndoActionKind::Rename, { { QStringLiteral("/a"), QStringLiteral("/b") } }, QStringLiteral("r") });
    auto undone = manager.popForUndo();
    manager.pushRedo(*undone);
    REQUIRE(manager.canRedo());
    REQUIRE_FALSE(manager.canUndo());

    auto redone = manager.popForRedo();
    REQUIRE(redone.has_value());
    manager.restoreForUndo(*redone); // undoable again
    REQUIRE(manager.canUndo());
    REQUIRE_FALSE(manager.canRedo());

    undone = manager.popForUndo();
    manager.pushRedo(*undone);
    manager.push({ UndoActionKind::Move, { { QStringLiteral("/c"), QStringLiteral("/d") } }, QStringLiteral("m") });
    REQUIRE_FALSE(manager.canRedo()); // a new action invalidates the redo list
}
