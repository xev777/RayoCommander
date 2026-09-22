// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "ui/theme/Theme.h"

#include <QObject>

namespace rc::ui {

class ThemeManager : public QObject {
    Q_OBJECT
public:
    explicit ThemeManager(QObject* parent = nullptr);

    const Theme& current() const { return m_current; }
    void setTheme(Theme theme);

signals:
    void themeChanged(const Theme& theme);

private:
    Theme m_current;
};

} // namespace rc::ui
