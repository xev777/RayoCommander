// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QColor>
#include <QIcon>

namespace rc::ui {

/// The toolbar and menu icons. They are drawn here, with vector paths (original artwork under the
/// project's own GPLv3 license, no third-party image files), in the color the current theme asks for, so
/// they stay crisp at any size and readable on the light and the dark theme alike.
enum class Icon {
    None = 0,
    Back, Forward, Up, Refresh,
    View, Edit, Copy, Move, Paste, Undo, NewFolder, Delete, Rename, Properties,
    Search, Bookmarks, Disk, Terminal, QuickView, Sync, Zip, Server, Transfers, Commands, Settings,
    Duplicates, EmptyFolder, Filter, Keyboard, Toolbar, Help, Update, Exit, Tabs, Compare, Folder, Network, Redo,
};

/// A multi-size icon for `icon` drawn in `color`.
QIcon makeIcon(Icon icon, const QColor& color);

} // namespace rc::ui
