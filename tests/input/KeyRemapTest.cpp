// SPDX-License-Identifier: GPL-3.0-or-later
#include "input/KeyDispatcher.h"
#include "input/KeymapTable.h"
#include "settings/AppSettings.h"

#include <QTemporaryDir>
#include <catch2/catch_test_macros.hpp>

using namespace rc::input;
using rc::core::CommandId;

namespace {
struct Reset {
    ~Reset() { setKeyRemaps({}); }
};
} // namespace

TEST_CASE("a remapped key triggers the command and the old key no longer does", "[KeyRemap]") {
    Reset reset;
    KeyDispatcher dispatcher;
    REQUIRE(dispatcher.resolve(QKeySequence(Qt::CTRL | Qt::Key_Q)) == CommandId::QuickView);

    setKeyRemaps({{"Ctrl+Q", "Ctrl+Shift+V"}});
    CHECK(dispatcher.resolve(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_V)) == CommandId::QuickView);
    CHECK_FALSE(dispatcher.resolve(QKeySequence(Qt::CTRL | Qt::Key_Q)).has_value());

    setKeyRemaps({});
    CHECK(dispatcher.resolve(QKeySequence(Qt::CTRL | Qt::Key_Q)) == CommandId::QuickView);
}

TEST_CASE("an empty remap unbinds the key", "[KeyRemap]") {
    Reset reset;
    KeyDispatcher dispatcher;
    setKeyRemaps({{"Ctrl+Q", ""}});
    CHECK_FALSE(dispatcher.resolve(QKeySequence(Qt::CTRL | Qt::Key_Q)).has_value());
    CHECK_FALSE(dispatcher.resolve(QKeySequence()).has_value()); // an unbound slot never matches "no key"
}

TEST_CASE("key remaps round-trip through the settings file", "[KeyRemap]") {
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    rc::settings::AppSettings settings(dir.filePath("s.ini"));
    CHECK(settings.keyRemaps().isEmpty());
    settings.setKeyRemaps({{"Ctrl+Q", "Ctrl+Shift+V"}, {"F8", ""}});
    const auto back = settings.keyRemaps();
    CHECK(back.size() == 2);
    CHECK(back.value("Ctrl+Q") == "Ctrl+Shift+V");
    CHECK(back.contains("F8"));
    CHECK(back.value("F8").isEmpty());
    settings.setKeyRemaps({});
    CHECK(settings.keyRemaps().isEmpty());
}
