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

TEST_CASE("Language packs are deduplicated by path and round-trip", "[AppSettings]") {
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    AppSettings settings(tempIniPath(dir));

    REQUIRE(settings.languageId() == "es");
    REQUIRE(settings.languagePacks().isEmpty());

    settings.addLanguagePack({ "Français", "/packs/fr.qm" });
    settings.addLanguagePack({ "Français (updated label)", "/packs/fr.qm" }); // same path: ignored
    settings.addLanguagePack({ "Deutsch", "/packs/de.qm" });

    const auto packs = settings.languagePacks();
    REQUIRE(packs.size() == 2);
    REQUIRE(packs[0].label == "Français");
    REQUIRE(packs[0].qmPath == "/packs/fr.qm");
    REQUIRE(packs[1].qmPath == "/packs/de.qm");

    settings.setLanguageId("/packs/fr.qm");
    REQUIRE(settings.languageId() == "/packs/fr.qm");
}

TEST_CASE("Compression level defaults to 6 and round-trips", "[AppSettings]") {
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    AppSettings settings(tempIniPath(dir));

    REQUIRE(settings.compressionLevel() == 6);
    settings.setCompressionLevel(9);
    REQUIRE(settings.compressionLevel() == 9);
}

TEST_CASE("Hidden files are hidden by default, like Explorer, and the setting round-trips", "[AppSettings]") {
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    AppSettings settings(tempIniPath(dir));

    REQUIRE_FALSE(settings.showHiddenFiles());
    settings.setShowHiddenFiles(true);
    REQUIRE(settings.showHiddenFiles());
}

TEST_CASE("Compact panel mode defaults to off and round-trips", "[AppSettings]") {
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    AppSettings settings(tempIniPath(dir));

    REQUIRE_FALSE(settings.compactPanels());
    settings.setCompactPanels(true);
    REQUIRE(settings.compactPanels());
}

TEST_CASE("Panel view mode is per side, defaults to full, and rejects bad values", "[AppSettings]") {
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    AppSettings settings(tempIniPath(dir));

    REQUIRE(settings.viewMode(PanelSide::Left) == 0);
    settings.setViewMode(PanelSide::Left, 2);
    REQUIRE(settings.viewMode(PanelSide::Left) == 2);
    REQUIRE(settings.viewMode(PanelSide::Right) == 0);
    settings.setViewMode(PanelSide::Right, 3);
    REQUIRE(settings.viewMode(PanelSide::Right) == 3);
    settings.setViewMode(PanelSide::Right, 99);
    REQUIRE(settings.viewMode(PanelSide::Right) == 0);
}

TEST_CASE("Session (tabs and active tab per side) round-trips and restore defaults to on", "[AppSettings]") {
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    AppSettings settings(tempIniPath(dir));

    REQUIRE(settings.restoreSession());
    REQUIRE(settings.sessionTabs(PanelSide::Left).isEmpty());
    settings.saveSessionSide(PanelSide::Left, { "C:/a", "D:/b" }, 1);
    settings.saveSessionSide(PanelSide::Right, { "C:/z" }, 0);
    REQUIRE(settings.sessionTabs(PanelSide::Left) == QStringList({ "C:/a", "D:/b" }));
    REQUIRE(settings.sessionActiveTab(PanelSide::Left) == 1);
    REQUIRE(settings.sessionTabs(PanelSide::Right) == QStringList({ "C:/z" }));
    settings.setRestoreSession(false);
    REQUIRE_FALSE(settings.restoreSession());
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
