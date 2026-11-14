// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>

namespace rc::filesystem {

enum class CaseMode { Keep, Upper, Lower, Title, Sentence };

/// "Tidy up" a file name (without its extension): '_' and '.' become spaces, runs of spaces collapse
/// to one, and the ends are trimmed. "mi_archivo..final__v2" -> "mi archivo final v2".
QString tidyName(const QString& base);

/// Removes accents and tildes (é -> e, ñ -> n, ü -> u); other characters are untouched.
QString stripAccents(const QString& text);

/// Changes the letter case. Title: "hola mundo" -> "Hola Mundo"; Sentence: "HOLA MUNDO" -> "Hola mundo".
QString applyCase(const QString& text, CaseMode mode);

} // namespace rc::filesystem
