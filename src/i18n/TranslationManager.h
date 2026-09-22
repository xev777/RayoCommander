// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QLocale>
#include <QObject>
#include <QTranslator>
#include <memory>

namespace rc::i18n {

/// Loads/swaps the app's .qm translation at runtime. Spanish is the tr() source text
/// itself (Qt's automatic fallback when no translator is installed), guaranteeing
/// Spanish is always complete and correct per the project's language priority -- English
/// ships as the one compiled catalog that needs translating for v1.
class TranslationManager : public QObject {
    Q_OBJECT
public:
    explicit TranslationManager(QObject* parent = nullptr);

    /// Installs the translator for `locale` (currently: "es" or anything else = English
    /// fallback with no translator installed). Emits languageChanged() so MainWindow can
    /// retranslate its UI.
    void setLanguage(const QLocale& locale);

    QLocale currentLanguage() const { return m_currentLocale; }

signals:
    void languageChanged(const QLocale& locale);

private:
    std::unique_ptr<QTranslator> m_translator;
    QLocale m_currentLocale;
};

} // namespace rc::i18n
