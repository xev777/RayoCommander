// SPDX-License-Identifier: GPL-3.0-or-later
#include "settings/AppSettings.h"

#include <QTemporaryDir>

#include <catch2/catch_test_macros.hpp>

using namespace rc::settings;
using rc::core::PanelSide;

namespace {
QString tempIniPath(QTemporaryDir& dir) {
    return dir.filePath("settings.ini");
}
} // namespace

TEST_CASE("Copy thread count defaults to automatic and round-trips", "[AppSettings]") {
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    AppSettings settings(tempIniPath(dir));

    REQUIRE(settings.copyThreadCount() == 0);
    settings.setCopyThreadCount(16);
    REQUIRE(settings.copyThreadCount() == 16);
}

TEST_CASE("User menu entries persist in order", "[AppSettings]") {
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    AppSettings settings(tempIniPath(dir));

    REQUIRE(settings.userMenuEntries().isEmpty());

    QVector<UserMenuEntry> entries = {
        { "Abrir terminal", "cmd.exe" },
        { "Listar", "dir" },
    };
    settings.setUserMenuEntries(entries);

    const auto loaded = settings.userMenuEntries();
    REQUIRE(loaded.size() == 2);
    REQUIRE(loaded[0].label == "Abrir terminal");
    REQUIRE(loaded[0].command == "cmd.exe");
    REQUIRE(loaded[1].label == "Listar");
}

TEST_CASE("Directory history is newest-first, deduplicated, and capped", "[AppSettings]") {
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    AppSettings settings(tempIniPath(dir));

    REQUIRE(settings.directoryHistory(PanelSide::Left).isEmpty());

    settings.addToDirectoryHistory(PanelSide::Left, "C:/a");
    settings.addToDirectoryHistory(PanelSide::Left, "C:/b");
    settings.addToDirectoryHistory(PanelSide::Left, "C:/a"); // re-visiting moves it to the front, no duplicate

    auto history = settings.directoryHistory(PanelSide::Left);
    REQUIRE(history.size() == 2);
    REQUIRE(history[0] == "C:/a");
    REQUIRE(history[1] == "C:/b");

    for (int i = 0; i < 25; ++i)
        settings.addToDirectoryHistory(PanelSide::Left, QStringLiteral("C:/dir%1").arg(i));
    REQUIRE(settings.directoryHistory(PanelSide::Left).size() == 20);

    // The two panels' histories never mix.
    REQUIRE(settings.directoryHistory(PanelSide::Right).isEmpty());
}
