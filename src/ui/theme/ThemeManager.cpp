// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/theme/ThemeManager.h"
#include "ui/theme/ClassicTheme.h"

namespace rc::ui {

ThemeManager::ThemeManager(QObject* parent) : QObject(parent), m_current(classicTheme()) {}

void ThemeManager::setTheme(Theme theme) {
    m_current = std::move(theme);
    emit themeChanged(m_current);
}

} // namespace rc::ui
