// SPDX-License-Identifier: GPL-3.0-or-later
#include "filesystem/NameTransforms.h"

namespace rc::filesystem {

QString tidyName(const QString& base) {
    QString out = base;
    out.replace(QLatin1Char('_'), QLatin1Char(' '));
    out.replace(QLatin1Char('.'), QLatin1Char(' '));
    return out.simplified();
}

QString stripAccents(const QString& text) {
    const QString decomposed = text.normalized(QString::NormalizationForm_D);
    QString out;
    out.reserve(decomposed.size());
    for (const QChar c : decomposed) {
        if (c.category() != QChar::Mark_NonSpacing)
            out.append(c);
    }
    return out.normalized(QString::NormalizationForm_C);
}

QString applyCase(const QString& text, CaseMode mode) {
    switch (mode) {
    case CaseMode::Keep:
        return text;
    case CaseMode::Upper:
        return text.toUpper();
    case CaseMode::Lower:
        return text.toLower();
    case CaseMode::Sentence: {
        QString out = text.toLower();
        for (int i = 0; i < out.size(); ++i) {
            if (out[i].isLetter()) {
                out[i] = out[i].toUpper();
                break;
            }
        }
        return out;
    }
    case CaseMode::Title: {
        QString out = text.toLower();
        bool startOfWord = true;
        for (int i = 0; i < out.size(); ++i) {
            if (out[i].isLetter()) {
                if (startOfWord)
                    out[i] = out[i].toUpper();
                startOfWord = false;
            } else if (out[i].isDigit() || out[i] == QLatin1Char('\'')) {
                startOfWord = false; // "2x", "don't": the letter after is not a new word
            } else {
                startOfWord = true;
            }
        }
        return out;
    }
    }
    return text;
}

} // namespace rc::filesystem
