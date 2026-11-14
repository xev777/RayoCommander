// SPDX-License-Identifier: GPL-3.0-or-later
#include "filesystem/NameTransforms.h"

#include <catch2/catch_test_macros.hpp>

using namespace rc::filesystem;

TEST_CASE("tidyName replaces separators and collapses spaces", "[NameTransforms]") {
    CHECK(tidyName(QStringLiteral("mi_archivo..final__v2")) == QStringLiteral("mi archivo final v2"));
    CHECK(tidyName(QStringLiteral("  ya limpio ")) == QStringLiteral("ya limpio"));
}

TEST_CASE("stripAccents removes accents and tildes only", "[NameTransforms]") {
    CHECK(stripAccents(QStringLiteral("Canción año Über")) == QStringLiteral("Cancion ano Uber"));
    CHECK(stripAccents(QStringLiteral("plain-123")) == QStringLiteral("plain-123"));
}

TEST_CASE("applyCase modes", "[NameTransforms]") {
    CHECK(applyCase(QStringLiteral("hOla Mundo"), CaseMode::Keep) == QStringLiteral("hOla Mundo"));
    CHECK(applyCase(QStringLiteral("hOla Mundo"), CaseMode::Upper) == QStringLiteral("HOLA MUNDO"));
    CHECK(applyCase(QStringLiteral("hOla Mundo"), CaseMode::Lower) == QStringLiteral("hola mundo"));
    CHECK(applyCase(QStringLiteral("hOLA mundo 2x"), CaseMode::Title) == QStringLiteral("Hola Mundo 2x"));
    CHECK(applyCase(QStringLiteral("HOLA MUNDO"), CaseMode::Sentence) == QStringLiteral("Hola mundo"));
}
