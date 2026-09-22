// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QColor>
#include <QFont>
#include <QString>

namespace rc::ui {

/// Plain color/font data. Palette-driven widgets (QTableView selection colors) and
/// custom-painted delegate cells (box-drawing borders) both read from one Theme
/// instance, so Dark/Light themes later are pure data additions -- zero panel-logic
/// changes. Not tied to Qt::Widgets rendering itself, only to Qt value types.
struct Theme {
    QString id;
    QString displayName;

    QColor panelBackground;
    QColor panelForeground;
    QColor menuBackground;
    QColor menuForeground;
    QColor selectionBackground;
    QColor selectionForeground;
    QColor activePanelBorder;
    QColor inactivePanelBorder;
    QColor dirForeground;

    QFont monospaceFont;
};

} // namespace rc::ui
