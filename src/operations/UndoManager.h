// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QPair>
#include <QString>
#include <QVector>
#include <optional>

namespace rc::operations {

enum class UndoActionKind { Copy, Move, Rename, CreateDirectory, Delete };

/// One reversible action. What `pairs` means depends on `kind`:
///  - Copy:            (source, destination created) -- undo sends the destination to the
///                      trash; the source is untouched by a copy, so nothing to restore.
///  - Move:             (original location, destination it was moved to) -- undo moves the
///                      destination back to the original location.
///  - Rename:           (old path, new path), one entry per renamed item (Ctrl+M can
///                      rename many at once) -- undo renames back old<-new.
///  - CreateDirectory:  a single (path, QString()) -- undo removes it, only if still empty.
struct UndoAction {
    UndoActionKind kind;
    QVector<QPair<QString, QString>> pairs;
    QString description; // human-readable, for the confirmation/result message
};

/// Bounded LIFO stack of recently completed, locally reversible file operations --
/// F5/F6 copy & move, F7 create directory, and rename (both the single-file Properties
/// dialog and Ctrl+M multi-rename) -- popped one at a time by Ctrl+Z. Actually performing
/// the reversal is MainWindow's job (it needs to show dialogs/messages and refresh
/// panels); this class only tracks *what* to reverse.
///
/// Deliberately does not cover F8 delete: that already goes through the system Recycle
/// Bin/Trash (QFile::moveToTrash), and reliably reversing one specific just-trashed item
/// would need undocumented, OS-version-specific shell internals -- restoring it from the
/// system trash's own UI is the more honest, robust way to undo a delete.
class UndoManager {
public:
    /// A new action invalidates whatever could have been redone.
    void push(UndoAction action) {
        m_redo.clear();
        m_stack.push_back(std::move(action));
        if (m_stack.size() > kMaxDepth)
            m_stack.pop_front();
    }

    bool canUndo() const { return !m_stack.isEmpty(); }

    std::optional<UndoAction> popForUndo() {
        if (m_stack.isEmpty())
            return std::nullopt;
        UndoAction action = m_stack.back();
        m_stack.pop_back();
        return action;
    }

    void clear() {
        m_stack.clear();
        m_redo.clear();
    }

    /// Redo (Ctrl+Y) exists only for renames and moves: redoing a copy would need the trashed copy back, and
    /// a delete or a created folder would be re-done blindly. An undone action goes here once it was fully reverted.
    static bool isRedoable(UndoActionKind kind) { return kind == UndoActionKind::Rename || kind == UndoActionKind::Move; }
    void pushRedo(UndoAction action) { m_redo.push_back(std::move(action)); }
    void clearRedo() { m_redo.clear(); }
    bool canRedo() const { return !m_redo.isEmpty(); }
    std::optional<UndoAction> popForRedo() {
        if (m_redo.isEmpty())
            return std::nullopt;
        UndoAction action = m_redo.back();
        m_redo.pop_back();
        return action;
    }
    /// A redone action is undoable again (without clearing the rest of the redo list).
    void restoreForUndo(UndoAction action) {
        m_stack.push_back(std::move(action));
        if (m_stack.size() > kMaxDepth)
            m_stack.pop_front();
    }

private:
    static constexpr int kMaxDepth = 100;
    QVector<UndoAction> m_stack;
    QVector<UndoAction> m_redo;
};

} // namespace rc::operations
