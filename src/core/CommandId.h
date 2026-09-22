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
};

} // namespace rc::core
