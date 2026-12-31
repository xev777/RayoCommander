// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace rc::core {

/// Closed set of user-invokable commands for the vertical-slice milestone. New
/// commands (View, Edit, Search, ...) get added here as later phases implement them;
/// nothing outside this enum needs to change for input::KeyDispatcher to route them.
enum class CommandId {
    SwitchPanel,
    MoveSelectionUp,
    MoveSelectionDown,
    MoveSelectionLeft,
    MoveSelectionRight,
    MoveSelectionHome,
    MoveSelectionEnd,
    MoveSelectionPageUp,
    MoveSelectionPageDown,
    ToggleSelection,
    EnterDirectory,
    ParentDirectory,
    CopySelected,
    RefreshPanel,
    SelectLeftPanelLocation,
    SelectRightPanelLocation,
    Cancel,
    Quit,

    // Norton Commander-style additions.
    UserMenu,            // F2
    JumpToDirectory,      // NCD
    CompareDirectories,
    CompareFiles,
    ComputeChecksum,
    OpenOptions,
    ToggleAppMenu, // F9
    Bookmarks,     // Ctrl+D
    OpenViewer,    // F3
    OpenEditor,    // F4
    Search,        // Alt+F7 (NCD's usual neighbor, "Find File")
    MultiRename,
    SplitFile,
    JoinFiles,

    // Core file-management operations (F6/F7/F8) and extras added alongside the editor
    // rework: the vertical slice shipped F5 Copy but left Move/CreateDir/Delete as
    // dimmed, unbound F-key labels -- these close that gap.
    MoveSelected,     // F6
    CreateDirectory,  // F7
    DeleteSelected,   // F8
    FileProperties,   // Alt+Enter
    OpenHelp,         // F1
    FindEmptyFolders, // Commands menu
    CustomizeToolbar, // Options menu: which toolbar buttons to show
    QuickFilter,      // Ctrl+F: filter the active panel by name
    ToggleFullScreen, // F11
    Redo,             // Ctrl+Y: redo an undone rename or move
    PanelFontLarger,  // Ctrl++ / Ctrl+wheel up
    PanelFontSmaller, // Ctrl+- / Ctrl+wheel down
    PanelFontReset,   // Ctrl+0
    FindDuplicates,   // Commands menu: files with identical content
    ShowTransfers,    // toolbar: bring up the Transfers window
    EditShortcuts,    // Options menu: change the keys of the named commands
    CheckUpdates,     // Help menu: ask GitHub whether a newer release exists (manual, never downloads)
    CompressToZip,
    CompressToArchive, // 7z / tar.gz through the system tar
    ExtractHere,

    // Robustness pass: visual disk-usage map, "open a command prompt right here" (normal
    // and elevated), and network-share navigation (the last one has no CommandId of its
    // own -- it's handled inline wherever a path is typed, not as a discrete action).
    DiskUsageAnalyzer,
    OpenCommandPromptHere,
    OpenCommandPromptHereElevated,

    /// Ctrl+Z: reverses the most recent copy/move/rename/create-directory -- see
    /// operations::UndoManager for exactly what's covered and why delete (F8) isn't.
    Undo,

    /// Ctrl+` : shows/hides the bottom terminal panel (ui::TerminalPanel).
    ToggleTerminal,

    /// Ctrl+T / Ctrl+W: "Pestañas por panel" -- open/close a tab on the requesting side.
    NewTab,
    CloseTab,

    /// Ctrl+Tab / Ctrl+Shift+Tab: cycle to the next/previous tab on the requesting side,
    /// wrapping around -- Total Commander's tab-switching shortcut.
    NextTab,
    PreviousTab,

    /// Alt+Left / Alt+Right: browser-style back/forward through this tab's own visited-
    /// directory history.
    NavigateBack,
    NavigateForward,

    /// Comandos -> "Abrir ruta de red...": prompts for a UNC path and navigates there.
    OpenNetworkPath,

    /// Ctrl+C / Ctrl+X / Ctrl+V: OS-clipboard copy/cut/paste, interoperable with Explorer/
    /// Finder -- distinct from CopySelected/MoveSelected (F5/F6), which always move
    /// between this app's own two panels rather than through the system clipboard.
    ClipboardCopy,
    ClipboardCut,
    ClipboardPaste,
    QuickView,
    SyncDirectories,
    RemoteCopy,
    CopyPath,
    CopyName,
    ViewFull,
    ViewMedium,
    ViewBrief,
    ViewThumbnails,
    SelectAll,
    RefreshAll,

    /// Shift+F6 (Total Commander's binding): rename the current row in place, immediately
    /// -- see MultiRename (Ctrl+M) for renaming many files at once by pattern instead.
    QuickRename,

    /// Comandos -> "Enviar a otro equipo...": send the marked files to another RayoCommander on the
    /// same network (see share::ShareSender and ui::SendToDeviceDialog).
    SendToDevice,
};

} // namespace rc::core
