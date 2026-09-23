// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/theme/ClassicTheme.h"

#include <QFontDatabase>

namespace rc::ui {

namespace {

QFont loadClassicFont() {
    // Bundled free/libre DOS-VGA-style font (see themes/classic/fonts/, own license
    // file alongside it) -- if it isn't present or fails to load, fall back to the
    // system's fixed-width font rather than hard-failing the app over a missing font.
    const int id = QFontDatabase::addApplicationFont(QStringLiteral(":/fonts/Px437_IBM_VGA_8x16.ttf"));
    if (id != -1) {
        const QStringList families = QFontDatabase::applicationFontFamilies(id);
        if (!families.isEmpty()) {
            QFont font(families.first());
            font.setStyleHint(QFont::Monospace);
            return font;
        }
    }
    return QFontDatabase::systemFont(QFontDatabase::FixedFont);
}

} // namespace

Theme classicTheme() {
    Theme theme;
    theme.id = QStringLiteral("classic");
    theme.displayName = QStringLiteral("Clásico");

    theme.panelBackground = QColor(0x00, 0x00, 0xAA);
    theme.panelForeground = QColor(0xAA, 0xAA, 0xAA);
    theme.menuBackground = QColor(0x00, 0xAA, 0xAA);
    theme.menuForeground = QColor(0x00, 0x00, 0x00);
    theme.selectionBackground = QColor(0xFF, 0xFF, 0x00);
    theme.selectionForeground = QColor(0x00, 0x00, 0x00);
    theme.activePanelBorder = QColor(0xFF, 0xFF, 0xFF);
    theme.inactivePanelBorder = QColor(0x00, 0xAA, 0xAA);
    theme.dirForeground = QColor(0xFF, 0xFF, 0xFF);
    theme.hiddenForeground = QColor(0x55, 0x55, 0x55); // dim gray, still readable on the blue panel
    theme.systemForeground = QColor(0xFF, 0x55, 0x55); // bright red -- classic NC-style attribute coloring

    theme.monospaceFont = loadClassicFont();
    theme.monospaceFont.setPointSize(11);
    theme.showIcons = false;

    return theme;
}

} // namespace rc::ui
