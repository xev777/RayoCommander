// SPDX-License-Identifier: GPL-3.0-or-later
#include "i18n/TranslationManager.h"

#include <QCoreApplication>
#include <QLocale>

namespace rc::i18n {

TranslationManager::TranslationManager(QObject* parent) : QObject(parent) {}

void TranslationManager::setLanguage(const QString& languageId) {
    if (m_translator) {
        QCoreApplication::removeTranslator(m_translator.get());
        m_translator.reset();
    }

    if (languageId == QStringLiteral("es")) {
        // Nothing to install -- Spanish is the tr() source text itself.
    } else if (languageId == QStringLiteral("en")) {
        auto translator = std::make_unique<QTranslator>();
        if (translator->load(QLocale(QLocale::English), QStringLiteral("rayocommander"), QStringLiteral("_"),
                              QStringLiteral(":/translations"))) {
            QCoreApplication::installTranslator(translator.get());
            m_translator = std::move(translator);
        }
        // If the .qm fails to load, we silently stay on the Spanish source strings --
        // never a hard failure over a missing translation pack.
    } else {
        // Anything else is treated as the absolute path of a user-loaded .qm file.
        auto translator = std::make_unique<QTranslator>();
        if (translator->load(languageId)) {
            QCoreApplication::installTranslator(translator.get());
            m_translator = std::move(translator);
        }
        // A bad/corrupt pack just falls back to the Spanish source text (no translator
        // installed), same as a missing "en" catalog above -- never a hard failure.
    }

    m_currentId = languageId;
    emit languageChanged(languageId);
}

} // namespace rc::i18n
