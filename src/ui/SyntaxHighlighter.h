// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QRegularExpression>
#include <QSyntaxHighlighter>
#include <QTextCharFormat>
#include <QVector>

namespace rc::ui {

/// Which of a handful of common languages a file's content should be colored as.
/// Deliberately small and extension-driven (not a real lexer/grammar per language) --
/// "Notepad++ style but not as advanced", per the brief this editor rework grew from.
enum class EditorLanguage {
    PlainText,
    Cpp,
    Python,
    Json,
    Xml,
    Markdown,
    Ini,
    Shell,
};

/// Picks a language from a file name's extension. Pure and free of any Qt GUI
/// dependency beyond QString, so it's usable directly from EditorDialog and testable on
/// its own.
EditorLanguage detectLanguage(const QString& fileName);

/// A single QSyntaxHighlighter driven by a per-language table of (regex, format) rules
/// built once in the constructor, plus C++'s /* */ block-comment handling (the one case
/// here that can't be expressed as a single-line regex rule).
class SyntaxHighlighter : public QSyntaxHighlighter {
    Q_OBJECT
public:
    SyntaxHighlighter(EditorLanguage language, QTextDocument* parent);

protected:
    void highlightBlock(const QString& text) override;

private:
    struct Rule {
        QRegularExpression pattern;
        QTextCharFormat format;
    };

    void addKeywordRule(const QStringList& keywords, const QTextCharFormat& format);

    EditorLanguage m_language;
    QVector<Rule> m_rules;

    QRegularExpression m_commentStart;
    QRegularExpression m_commentEnd;
    QTextCharFormat m_commentFormat;
};

} // namespace rc::ui
