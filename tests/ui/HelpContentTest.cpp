// SPDX-License-Identifier: GPL-3.0-or-later
// The help text is the single source for F1, the "?" buttons and the exported guide: make sure every
// topic is complete and that every topic id a dialog asks for really exists.
#include "ui/HelpContent.h"

#include <catch2/catch_test_macros.hpp>

#include <QSet>

using namespace rc::ui;

TEST_CASE("every help topic has a title, a summary and text, with a unique id", "[help]") {
    QSet<QString> seen;
    REQUIRE(helpTopics().size() >= 10);
    for (const HelpTopic& t : helpTopics()) {
        INFO(t.id.toStdString());
        CHECK_FALSE(t.id.isEmpty());
        CHECK_FALSE(t.title.isEmpty());
        CHECK_FALSE(t.summary.isEmpty());
        CHECK(t.html.size() > 80);
        CHECK_FALSE(seen.contains(t.id));
        seen.insert(t.id);
    }
}

TEST_CASE("topics requested by the dialogs exist", "[help]") {
    // ids passed to HelpDialog::addHelpButton in the dialogs
    for (const char* id : {"sync", "search", "diskusage", "panels", "rename", "settings", "remote", "copy", "transfers", "shortcuts", "duplicates", "emptyfolders", "toolbar"})
        CHECK_FALSE(helpTopic(QString::fromLatin1(id)).id.isEmpty());
    CHECK(helpTopic(QStringLiteral("nope")).id.isEmpty());
}

TEST_CASE("the exported guide lists every topic", "[help]") {
    const QString html = helpGuideHtml();
    for (const HelpTopic& t : helpTopics())
        CHECK(html.contains(QStringLiteral("id=\"%1\"").arg(t.id)));
}

#include <QCoreApplication>
#include <QFileInfo>
#include <QTranslator>

TEST_CASE("the help follows the UI language", "[help][i18n]") {
    const QString qm = QStringLiteral(RC_BUILD_QM_DIR "/rayocommander_en.qm");
    if (!QFileInfo::exists(qm))
        SKIP("English catalog not compiled yet");
    int argc = 1;
    char argv0[8] = "rc_test";
    char* argv[1] = { argv0 };
    QCoreApplication app{ argc, argv }; // translators need an application instance
    const QString spanishTitle = helpTopic(QStringLiteral("intro")).title;

    QTranslator translator;
    REQUIRE(translator.load(qm));
    QCoreApplication::installTranslator(&translator);
    const HelpTopic english = helpTopic(QStringLiteral("intro"));
    CHECK(english.title == QStringLiteral("What is RayoCommander?"));
    CHECK(english.html.contains(QStringLiteral("two-panel")));
    CHECK(english.title != spanishTitle);
    // every topic is translated: no Spanish accents-only words left in titles
    for (const HelpTopic& t : helpTopics())
        CHECK_FALSE(t.title.contains(QStringLiteral("¿")));
    QCoreApplication::removeTranslator(&translator);
    CHECK(helpTopic(QStringLiteral("intro")).title == spanishTitle); // and back to Spanish
}
