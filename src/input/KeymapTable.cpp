// SPDX-License-Identifier: GPL-3.0-or-later
#include "input/KeymapTable.h"

namespace rc::input {

using core::CommandId;

const QVector<KeyBinding>& defaultBindings() {
    static const QVector<KeyBinding> table = {
        // Spec keyboard matrix (section 6), vertical-slice subset.
        { QKeySequence(Qt::Key_F1), CommandId::OpenHelp },
        { QKeySequence(Qt::Key_F2), CommandId::QuickRename }, // as in Windows Explorer
        { QKeySequence(Qt::Key_F11), CommandId::ToggleFullScreen },
        { QKeySequence(Qt::CTRL | Qt::Key_Plus), CommandId::PanelFontLarger },
        { QKeySequence(Qt::CTRL | Qt::Key_Equal), CommandId::PanelFontLarger },
        { QKeySequence(Qt::CTRL | Qt::Key_Minus), CommandId::PanelFontSmaller },
        { QKeySequence(Qt::CTRL | Qt::Key_0), CommandId::PanelFontReset },
        { QKeySequence(Qt::Key_F12), CommandId::UserMenu },   // own commands (was F2)
        { QKeySequence(Qt::ALT | Qt::Key_Up), CommandId::ParentDirectory },
        { QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_N), CommandId::CreateDirectory },
        { QKeySequence(Qt::CTRL | Qt::Key_L), CommandId::JumpToDirectory },
        { QKeySequence(Qt::CTRL | Qt::Key_E), CommandId::Search },
        { QKeySequence(Qt::Key_F3), CommandId::OpenViewer },
        { QKeySequence(Qt::Key_F4), CommandId::OpenEditor },
        { QKeySequence(Qt::Key_F5), CommandId::CopySelected },
        { QKeySequence(Qt::Key_F6), CommandId::MoveSelected },
        { QKeySequence(Qt::Key_F7), CommandId::CreateDirectory },
        { QKeySequence(Qt::Key_F8), CommandId::DeleteSelected },
        { QKeySequence(Qt::Key_Delete), CommandId::DeleteSelected }, // matches Explorer's own primary delete key
        { QKeySequence(Qt::Key_F9), CommandId::ToggleAppMenu },
        { QKeySequence(Qt::Key_F10), CommandId::Quit },
        { QKeySequence(Qt::Key_Tab), CommandId::SwitchPanel },
        { QKeySequence(Qt::Key_Insert), CommandId::ToggleSelection },
        { QKeySequence(Qt::Key_Space), CommandId::ToggleSelection },
        { QKeySequence(Qt::Key_Escape), CommandId::Cancel },
        { QKeySequence(Qt::ALT | Qt::Key_Return), CommandId::FileProperties },
        { QKeySequence(Qt::ALT | Qt::Key_F1), CommandId::SelectLeftPanelLocation },
        { QKeySequence(Qt::ALT | Qt::Key_F2), CommandId::SelectRightPanelLocation },
        { QKeySequence(Qt::ALT | Qt::Key_F7), CommandId::Search }, // classic NC "Find File"
        { QKeySequence(Qt::CTRL | Qt::Key_R), CommandId::RefreshPanel },
        { QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_R), CommandId::RefreshAll },
        { QKeySequence(Qt::CTRL | Qt::Key_D), CommandId::Bookmarks },
        { QKeySequence(Qt::CTRL | Qt::Key_M), CommandId::MultiRename },
        { QKeySequence(Qt::CTRL | Qt::Key_Z), CommandId::Undo },
        { QKeySequence(Qt::CTRL | Qt::Key_Y), CommandId::Redo },
        { QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Z), CommandId::Redo },
        { QKeySequence(Qt::CTRL | Qt::Key_QuoteLeft), CommandId::ToggleTerminal },
        { QKeySequence(Qt::CTRL | Qt::Key_T), CommandId::NewTab },
        { QKeySequence(Qt::CTRL | Qt::Key_W), CommandId::CloseTab },
        { QKeySequence(Qt::CTRL | Qt::Key_Tab), CommandId::NextTab },
        { QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Tab), CommandId::PreviousTab },
        { QKeySequence(Qt::ALT | Qt::Key_Left), CommandId::NavigateBack },
        { QKeySequence(Qt::ALT | Qt::Key_Right), CommandId::NavigateForward },
        { QKeySequence(Qt::CTRL | Qt::Key_C), CommandId::ClipboardCopy },
        { QKeySequence(Qt::CTRL | Qt::Key_X), CommandId::ClipboardCut },
        { QKeySequence(Qt::CTRL | Qt::Key_V), CommandId::ClipboardPaste },
        { QKeySequence(Qt::CTRL | Qt::Key_Q), CommandId::QuickView },
        { QKeySequence(Qt::CTRL | Qt::Key_F), CommandId::QuickFilter },
        { QKeySequence(Qt::CTRL | Qt::Key_A), CommandId::SelectAll },
        { QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_S), CommandId::SyncDirectories },
        { QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_F), CommandId::RemoteCopy },
        { QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_C), CommandId::CopyPath },
        { QKeySequence(Qt::CTRL | Qt::Key_F1), CommandId::ViewBrief },
        { QKeySequence(Qt::CTRL | Qt::Key_F2), CommandId::ViewMedium },
        { QKeySequence(Qt::CTRL | Qt::Key_F3), CommandId::ViewFull },
        { QKeySequence(Qt::CTRL | Qt::Key_F4), CommandId::ViewThumbnails },
        { QKeySequence(Qt::SHIFT | Qt::Key_F6), CommandId::QuickRename },

        // Panel navigation (FR-003): arrows, Home/End, PageUp/PageDown, Enter/Backspace.
        { QKeySequence(Qt::Key_Up), CommandId::MoveSelectionUp },
        { QKeySequence(Qt::Key_Down), CommandId::MoveSelectionDown },
        { QKeySequence(Qt::Key_Left), CommandId::MoveSelectionLeft },
        { QKeySequence(Qt::Key_Right), CommandId::MoveSelectionRight },
        { QKeySequence(Qt::Key_Home), CommandId::MoveSelectionHome },
        { QKeySequence(Qt::Key_End), CommandId::MoveSelectionEnd },
        { QKeySequence(Qt::Key_PageUp), CommandId::MoveSelectionPageUp },
        { QKeySequence(Qt::Key_PageDown), CommandId::MoveSelectionPageDown },
        { QKeySequence(Qt::Key_Return), CommandId::EnterDirectory },
        { QKeySequence(Qt::Key_Enter), CommandId::EnterDirectory },
        { QKeySequence(Qt::Key_Backspace), CommandId::ParentDirectory },
    };
    return table;
}

namespace {
KeyRemap& remapStore() {
    static KeyRemap remaps;
    return remaps;
}
} // namespace

void setKeyRemaps(const KeyRemap& remaps) {
    remapStore() = remaps;
}

const KeyRemap& keyRemaps() {
    return remapStore();
}

QKeySequence effectiveSequence(const KeyBinding& binding) {
    const auto it = remapStore().constFind(binding.sequence.toString(QKeySequence::PortableText));
    if (it == remapStore().constEnd())
        return binding.sequence;
    return QKeySequence(it.value(), QKeySequence::PortableText); // empty text -> empty (unbound) sequence
}

} // namespace rc::input
