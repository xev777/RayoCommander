// SPDX-License-Identifier: GPL-3.0-or-later
#include "i18n/TranslationManager.h"

#include <QCoreApplication>

namespace rc::i18n {

TranslationManager::TranslationManager(QObject* parent) : QObject(parent) {}

void TranslationManager::setLanguage(const QLocale& locale) {
    if (m_translator) {
        QCoreApplication::removeTranslator(m_translator.get());
        m_translator.reset();
    }

    if (locale.language() == QLocale::English) {
        auto translator = std::make_unique<QTranslator>();
        if (translator->load(locale, QStringLiteral("rayocommander"), QStringLiteral("_"),
                              QStringLiteral(":/translations"))) {
            QCoreApplication::installTranslator(translator.get());
            m_translator = std::move(translator);
        }
        // If the .qm fails to load, we silently stay on the Spanish source strings --
        // never a hard failure over a missing translation pack.
    }

    m_currentLocale = locale;
    emit languageChanged(locale);
}

} // namespace rc::i18n
