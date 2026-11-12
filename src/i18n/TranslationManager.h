// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>
#include <QString>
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

    /// `languageId` is "es" (no translator -- Spanish is the tr() source text itself),
    /// "en" (the bundled compiled catalog, loaded from the app's own resources), or the
    /// absolute path to a user-loaded .qm file (see AppSettings::languagePacks()).
    /// Emits languageChanged() so MainWindow can retranslate its UI either way.
    void setLanguage(const QString& languageId);

    QString currentLanguageId() const { return m_currentId; }

signals:
    void languageChanged(const QString& languageId);

private:
    std::unique_ptr<QTranslator> m_translator;
    std::unique_ptr<QTranslator> m_qtTranslator; // Qt's own texts (OK, Cancel, Yes, No...) in Spanish
    QString m_currentId = QStringLiteral("es");
};

} // namespace rc::i18n
