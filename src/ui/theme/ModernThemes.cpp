// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/theme/ModernThemes.h"

#include <QFontDatabase>

namespace rc::ui {

namespace {
QFont systemMonospace() {
    QFont font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    font.setPointSize(10);
    return font;
}
} // namespace

Theme modernDarkTheme() {
    Theme theme;
    theme.id = QStringLiteral("dark");
    theme.displayName = QStringLiteral("Oscuro");

    theme.panelBackground = QColor(0x1E, 0x1E, 0x1E);
    theme.panelForeground = QColor(0xD4, 0xD4, 0xD4);
    theme.menuBackground = QColor(0x2D, 0x2D, 0x30);
    theme.menuForeground = QColor(0xFF, 0xFF, 0xFF);
    theme.selectionBackground = QColor(0x26, 0x4F, 0x78);
    theme.selectionForeground = QColor(0xFF, 0xFF, 0xFF);
    theme.activePanelBorder = QColor(0x56, 0x9C, 0xD6);
    theme.inactivePanelBorder = QColor(0x3F, 0x3F, 0x46);
    theme.dirForeground = QColor(0x4E, 0xC9, 0xB0);

    theme.monospaceFont = systemMonospace();
    return theme;
}

Theme modernLightTheme() {
    Theme theme;
    theme.id = QStringLiteral("light");
    theme.displayName = QStringLiteral("Claro");

    theme.panelBackground = QColor(0xFF, 0xFF, 0xFF);
    theme.panelForeground = QColor(0x1E, 0x1E, 0x1E);
    theme.menuBackground = QColor(0xF3, 0xF3, 0xF3);
    theme.menuForeground = QColor(0x00, 0x00, 0x00);
    theme.selectionBackground = QColor(0xCC, 0xE8, 0xFF);
    theme.selectionForeground = QColor(0x00, 0x00, 0x00);
    theme.activePanelBorder = QColor(0x00, 0x78, 0xD4);
    theme.inactivePanelBorder = QColor(0xD0, 0xD0, 0xD0);
    theme.dirForeground = QColor(0x00, 0x5A, 0x9E);

    theme.monospaceFont = systemMonospace();
    return theme;
}

} // namespace rc::ui
