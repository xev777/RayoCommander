// SPDX-License-Identifier: GPL-3.0-or-later
// The English catalog must stay complete: no "unfinished" or empty entries. When a string is added
// to the code, run scripts\update_translations.cmd and translate the new entries (this test fails until then).
#include <catch2/catch_test_macros.hpp>

#include <QFile>
#include <QXmlStreamReader>

TEST_CASE("the English translation catalog has no unfinished or empty entries", "[i18n]") {
    QFile file(QStringLiteral(RC_TRANSLATIONS_DIR "/rayocommander_en.ts"));
    REQUIRE(file.open(QIODevice::ReadOnly));
    QXmlStreamReader xml(&file);
    int messages = 0;
    int unfinished = 0;
    int empty = 0;
    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isStartElement() && xml.name() == QLatin1String("message"))
            ++messages;
        if (xml.isStartElement() && xml.name() == QLatin1String("translation")) {
            if (xml.attributes().hasAttribute(QStringLiteral("type")))
                ++unfinished;
            if (xml.readElementText().isEmpty())
                ++empty;
        }
    }
    REQUIRE_FALSE(xml.hasError());
    CHECK(messages > 700);
    CHECK(unfinished == 0);
    CHECK(empty == 0);
}

#include <QCoreApplication>
#include <QTranslator>

TEST_CASE("Qt's own Spanish catalog translates the standard buttons", "[i18n]") {
    int argc = 1;
    char argv0[8] = "rc_test";
    char* argv[1] = { argv0 };
    QCoreApplication app{ argc, argv };
    QTranslator qt;
    REQUIRE(qt.load(QStringLiteral(RC_TRANSLATIONS_DIR "/qtbase_es.qm")));
    app.installTranslator(&qt);
    CHECK(QCoreApplication::translate("QPlatformTheme", "Cancel") == QStringLiteral("Cancelar"));
    CHECK(QCoreApplication::translate("QPlatformTheme", "OK") == QStringLiteral("Aceptar"));
}
