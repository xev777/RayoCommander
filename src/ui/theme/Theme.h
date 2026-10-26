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
    /// Look of rows marked for an operation (copy/move/delete). Optional: when invalid the legacy
    /// look is used (marked text drawn in the selection colour), which suits Classic's yellow-on-blue
    /// but vanished on the Light theme (light-blue text on white).
    QColor markedBackground;
    QColor markedForeground;
    QColor activePanelBorder;
    QColor inactivePanelBorder;
    QColor dirForeground;
    QColor hiddenForeground; // dimmed -- a hidden file/folder, still deletable
    QColor systemForeground; // stands out -- a Windows system-protected file (never deletable, see F8)

    // Despite the name, this is the theme's general UI font (panels, path labels, the
    // command line, the F-key bar): the Classic theme genuinely needs it monospace for
    // its DOS look, but Dark/Light deliberately use a proportional system UI font
    // instead (matching Explorer, not a terminal) -- nothing about how it's *used*
    // assumes fixed-width.
    QFont monospaceFont;

    // Modern (Dark/Light) themes show small file/folder icons in the Name column, like
    // Explorer; Classic stays pure text, matching the authentic DOS look.
    bool showIcons = false;
};

} // namespace rc::ui
