// SPDX-License-Identifier: GPL-3.0-or-later
#include "input/KeyDispatcher.h"
#include "input/KeymapTable.h"

#include <catch2/catch_test_macros.hpp>

using namespace rc::input;
using rc::core::CommandId;

TEST_CASE("Every default binding resolves to its own command", "[KeyDispatcher]") {
    KeyDispatcher dispatcher;
    for (const KeyBinding& binding : defaultBindings()) {
        const auto resolved = dispatcher.resolve(binding.sequence);
        REQUIRE(resolved.has_value());
        REQUIRE(*resolved == binding.command);
    }
}

TEST_CASE("An unbound key resolves to nothing", "[KeyDispatcher]") {
    KeyDispatcher dispatcher;
    const auto resolved = dispatcher.resolve(QKeySequence(Qt::Key_A));
    REQUIRE_FALSE(resolved.has_value());
}

TEST_CASE("Alt+F1 and Alt+F2 route to distinct panel-targeted commands", "[KeyDispatcher]") {
    KeyDispatcher dispatcher;
    const auto left = dispatcher.resolve(QKeySequence(Qt::ALT | Qt::Key_F1));
    const auto right = dispatcher.resolve(QKeySequence(Qt::ALT | Qt::Key_F2));

    REQUIRE(left.has_value());
    REQUIRE(right.has_value());
    REQUIRE(*left == CommandId::SelectLeftPanelLocation);
    REQUIRE(*right == CommandId::SelectRightPanelLocation);
    REQUIRE(*left != *right);
}
