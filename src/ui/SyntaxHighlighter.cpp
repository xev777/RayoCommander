// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/SyntaxHighlighter.h"

#include <QFileInfo>
#include <QHash>

namespace rc::ui {

EditorLanguage detectLanguage(const QString& fileName) {
    const QString ext = QFileInfo(fileName).suffix().toLower();

    static const QHash<QString, EditorLanguage> map = {
        { QStringLiteral("c"), EditorLanguage::Cpp },
        { QStringLiteral("h"), EditorLanguage::Cpp },
        { QStringLiteral("cpp"), EditorLanguage::Cpp },
        { QStringLiteral("hpp"), EditorLanguage::Cpp },
        { QStringLiteral("cc"), EditorLanguage::Cpp },
        { QStringLiteral("cxx"), EditorLanguage::Cpp },
        { QStringLiteral("hh"), EditorLanguage::Cpp },
        { QStringLiteral("py"), EditorLanguage::Python },
        { QStringLiteral("pyw"), EditorLanguage::Python },
        { QStringLiteral("json"), EditorLanguage::Json },
        { QStringLiteral("xml"), EditorLanguage::Xml },
        { QStringLiteral("html"), EditorLanguage::Xml },
        { QStringLiteral("htm"), EditorLanguage::Xml },
        { QStringLiteral("qrc"), EditorLanguage::Xml },
        { QStringLiteral("ui"), EditorLanguage::Xml },
        { QStringLiteral("md"), EditorLanguage::Markdown },
        { QStringLiteral("markdown"), EditorLanguage::Markdown },
        { QStringLiteral("ini"), EditorLanguage::Ini },
        { QStringLiteral("cfg"), EditorLanguage::Ini },
        { QStringLiteral("conf"), EditorLanguage::Ini },
        { QStringLiteral("toml"), EditorLanguage::Ini },
        { QStringLiteral("sh"), EditorLanguage::Shell },
        { QStringLiteral("bash"), EditorLanguage::Shell },
        { QStringLiteral("zsh"), EditorLanguage::Shell },
    };
    return map.value(ext, EditorLanguage::PlainText);
}

namespace {

QTextCharFormat makeFormat(const QColor& color, bool bold = false, bool italic = false) {
    QTextCharFormat format;
    format.setForeground(color);
    if (bold)
        format.setFontWeight(QFont::Bold);
    format.setFontItalic(italic);
    return format;
}

const QStringList& cppKeywords() {
    static const QStringList keywords = {
        QStringLiteral("\\bclass\\b"),    QStringLiteral("\\bstruct\\b"), QStringLiteral("\\benum\\b"),
        QStringLiteral("\\bnamespace\\b"), QStringLiteral("\\btemplate\\b"), QStringLiteral("\\btypename\\b"),
        QStringLiteral("\\bpublic\\b"),   QStringLiteral("\\bprivate\\b"), QStringLiteral("\\bprotected\\b"),
        QStringLiteral("\\bvirtual\\b"),  QStringLiteral("\\boverride\\b"), QStringLiteral("\\bconst\\b"),
        QStringLiteral("\\bstatic\\b"),   QStringLiteral("\\breturn\\b"), QStringLiteral("\\bif\\b"),
        QStringLiteral("\\belse\\b"),     QStringLiteral("\\bfor\\b"), QStringLiteral("\\bwhile\\b"),
        QStringLiteral("\\bdo\\b"),       QStringLiteral("\\bswitch\\b"), QStringLiteral("\\bcase\\b"),
        QStringLiteral("\\bbreak\\b"),    QStringLiteral("\\bcontinue\\b"), QStringLiteral("\\bnew\\b"),
        QStringLiteral("\\bdelete\\b"),   QStringLiteral("\\bnullptr\\b"), QStringLiteral("\\btrue\\b"),
        QStringLiteral("\\bfalse\\b"),    QStringLiteral("\\bvoid\\b"), QStringLiteral("\\bint\\b"),
        QStringLiteral("\\bbool\\b"),     QStringLiteral("\\bchar\\b"), QStringLiteral("\\bauto\\b"),
        QStringLiteral("\\bconstexpr\\b"), QStringLiteral("\\busing\\b"), QStringLiteral("\\btypedef\\b"),
        QStringLiteral("\\bexplicit\\b"), QStringLiteral("\\bthis\\b"),
    };
    return keywords;
}

const QStringList& pythonKeywords() {
    static const QStringList keywords = {
        QStringLiteral("\\bdef\\b"),    QStringLiteral("\\bclass\\b"),  QStringLiteral("\\breturn\\b"),
        QStringLiteral("\\bif\\b"),     QStringLiteral("\\belif\\b"),   QStringLiteral("\\belse\\b"),
        QStringLiteral("\\bfor\\b"),    QStringLiteral("\\bwhile\\b"),  QStringLiteral("\\bin\\b"),
        QStringLiteral("\\bimport\\b"), QStringLiteral("\\bfrom\\b"),   QStringLiteral("\\bas\\b"),
        QStringLiteral("\\btry\\b"),    QStringLiteral("\\bexcept\\b"), QStringLiteral("\\bfinally\\b"),
        QStringLiteral("\\bwith\\b"),   QStringLiteral("\\blambda\\b"), QStringLiteral("\\bNone\\b"),
        QStringLiteral("\\bTrue\\b"),   QStringLiteral("\\bFalse\\b"),  QStringLiteral("\\bself\\b"),
        QStringLiteral("\\byield\\b"),  QStringLiteral("\\bpass\\b"),   QStringLiteral("\\braise\\b"),
        QStringLiteral("\\bnot\\b"),    QStringLiteral("\\band\\b"),    QStringLiteral("\\bor\\b"),
    };
    return keywords;
}

const QStringList& shellKeywords() {
    static const QStringList keywords = {
        QStringLiteral("\\bif\\b"),   QStringLiteral("\\bthen\\b"), QStringLiteral("\\belse\\b"),
        QStringLiteral("\\bfi\\b"),   QStringLiteral("\\bfor\\b"),  QStringLiteral("\\bdo\\b"),
        QStringLiteral("\\bdone\\b"), QStringLiteral("\\bwhile\\b"), QStringLiteral("\\bcase\\b"),
        QStringLiteral("\\besac\\b"), QStringLiteral("\\bfunction\\b"), QStringLiteral("\\breturn\\b"),
        QStringLiteral("\\bexport\\b"), QStringLiteral("\\blocal\\b"),
    };
    return keywords;
}

} // namespace

void SyntaxHighlighter::addKeywordRule(const QStringList& keywords, const QTextCharFormat& format) {
    for (const QString& pattern : keywords)
        m_rules.push_back({ QRegularExpression(pattern), format });
}

SyntaxHighlighter::SyntaxHighlighter(EditorLanguage language, QTextDocument* parent)
    : QSyntaxHighlighter(parent), m_language(language) {
    const QTextCharFormat keywordFormat = makeFormat(QColor(0x35, 0x6b, 0xd6), true);
    const QTextCharFormat stringFormat = makeFormat(QColor(0xa3, 0x1e, 0x1e));
    const QTextCharFormat numberFormat = makeFormat(QColor(0x0b, 0x82, 0x7a));
    const QTextCharFormat commentFormat = makeFormat(QColor(0x6a, 0x6a, 0x6a), false, true);
    const QTextCharFormat preprocessorFormat = makeFormat(QColor(0x7a, 0x3e, 0x9e));
    const QTextCharFormat tagFormat = makeFormat(QColor(0x35, 0x6b, 0xd6), true);
    const QTextCharFormat headingFormat = makeFormat(QColor(0x35, 0x6b, 0xd6), true);
    const QTextCharFormat sectionFormat = makeFormat(QColor(0x7a, 0x3e, 0x9e), true);

    switch (language) {
    case EditorLanguage::Cpp:
        addKeywordRule(cppKeywords(), keywordFormat);
        m_rules.push_back({ QRegularExpression(QStringLiteral("^\\s*#\\w+")), preprocessorFormat });
        m_rules.push_back({ QRegularExpression(QStringLiteral("\\b[0-9]+\\.?[0-9]*\\b")), numberFormat });
        m_rules.push_back({ QRegularExpression(QStringLiteral("\"(\\\\.|[^\"\\\\])*\"")), stringFormat });
        m_rules.push_back({ QRegularExpression(QStringLiteral("//[^\n]*")), commentFormat });
        m_commentStart = QRegularExpression(QStringLiteral("/\\*"));
        m_commentEnd = QRegularExpression(QStringLiteral("\\*/"));
        m_commentFormat = commentFormat;
        break;
    case EditorLanguage::Python:
        addKeywordRule(pythonKeywords(), keywordFormat);
        m_rules.push_back({ QRegularExpression(QStringLiteral("\\b[0-9]+\\.?[0-9]*\\b")), numberFormat });
        m_rules.push_back({ QRegularExpression(QStringLiteral("\"(\\\\.|[^\"\\\\])*\"")), stringFormat });
        m_rules.push_back({ QRegularExpression(QStringLiteral("'(\\\\.|[^'\\\\])*'")), stringFormat });
        m_rules.push_back({ QRegularExpression(QStringLiteral("#[^\n]*")), commentFormat });
        break;
    case EditorLanguage::Shell:
        addKeywordRule(shellKeywords(), keywordFormat);
        m_rules.push_back({ QRegularExpression(QStringLiteral("\\$\\w+")), preprocessorFormat });
        m_rules.push_back({ QRegularExpression(QStringLiteral("\"(\\\\.|[^\"\\\\])*\"")), stringFormat });
        m_rules.push_back({ QRegularExpression(QStringLiteral("'(\\\\.|[^'\\\\])*'")), stringFormat });
        m_rules.push_back({ QRegularExpression(QStringLiteral("#[^\n]*")), commentFormat });
        break;
    case EditorLanguage::Json:
        m_rules.push_back({ QRegularExpression(QStringLiteral("\"(\\\\.|[^\"\\\\])*\"\\s*:")), preprocessorFormat });
        m_rules.push_back({ QRegularExpression(QStringLiteral("\"(\\\\.|[^\"\\\\])*\"")), stringFormat });
        m_rules.push_back({ QRegularExpression(QStringLiteral("\\b[0-9]+\\.?[0-9]*\\b")), numberFormat });
        m_rules.push_back({ QRegularExpression(QStringLiteral("\\btrue\\b|\\bfalse\\b|\\bnull\\b")), keywordFormat });
        break;
    case EditorLanguage::Xml:
        m_rules.push_back({ QRegularExpression(QStringLiteral("</?[A-Za-z0-9_:\\-]+")), tagFormat });
        m_rules.push_back({ QRegularExpression(QStringLiteral("\"[^\"]*\"")), stringFormat });
        m_rules.push_back({ QRegularExpression(QStringLiteral("<!--[^\n]*-->")), commentFormat });
        break;
    case EditorLanguage::Markdown:
        m_rules.push_back({ QRegularExpression(QStringLiteral("^#{1,6}[^\n]*")), headingFormat });
        m_rules.push_back({ QRegularExpression(QStringLiteral("\\*\\*[^*\n]+\\*\\*")), keywordFormat });
        m_rules.push_back({ QRegularExpression(QStringLiteral("`[^`\n]+`")), stringFormat });
        m_rules.push_back({ QRegularExpression(QStringLiteral("\\[[^\\]\n]*\\]\\([^)\n]*\\)")), preprocessorFormat });
        break;
    case EditorLanguage::Ini:
        m_rules.push_back({ QRegularExpression(QStringLiteral("^\\[[^\\]\n]*\\]")), sectionFormat });
        m_rules.push_back({ QRegularExpression(QStringLiteral("^[^=\n]+(?==)")), keywordFormat });
        m_rules.push_back({ QRegularExpression(QStringLiteral("^[;#][^\n]*")), commentFormat });
        break;
    case EditorLanguage::PlainText:
        break;
    }
}

void SyntaxHighlighter::highlightBlock(const QString& text) {
    for (const Rule& rule : m_rules) {
        auto it = rule.pattern.globalMatch(text);
        while (it.hasNext()) {
            const QRegularExpressionMatch match = it.next();
            setFormat(match.capturedStart(), match.capturedLength(), rule.format);
        }
    }

    if (m_language != EditorLanguage::Cpp)
        return;

    // C++'s /* */ block comments are the one rule that can span multiple blocks, so it
    // needs the QSyntaxHighlighter block-state carryover instead of a single-line regex.
    setCurrentBlockState(0);
    int startIndex = 0;
    if (previousBlockState() != 1)
        startIndex = text.indexOf(m_commentStart);

    while (startIndex >= 0) {
        const QRegularExpressionMatch endMatch = m_commentEnd.match(text, startIndex);
        int endIndex = endMatch.capturedStart();
        int length = 0;
        if (endIndex == -1) {
            setCurrentBlockState(1);
            length = text.length() - startIndex;
        } else {
            length = endIndex - startIndex + endMatch.capturedLength();
        }
        setFormat(startIndex, length, m_commentFormat);
        startIndex = text.indexOf(m_commentStart, startIndex + length);
    }
}

} // namespace rc::ui
