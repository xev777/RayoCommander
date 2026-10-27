// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/CommandId.h"
#include "input/KeyDispatcher.h"

#include <QElapsedTimer>
#include <QModelIndex>
#include <QString>

class QAbstractItemView;
class QKeyEvent;
class QMimeData;
class QMouseEvent;

namespace rc::ui {

/// What PanelViewLogic needs from the widget it drives (a table, or the multi-column list).
class PanelViewHost {
public:
    virtual ~PanelViewHost() = default;
    virtual QAbstractItemView* itemView() = 0;
    /// The Qt base-class key handler (QTableView::keyPressEvent / QListView::keyPressEvent).
    virtual void baseKeyPress(QKeyEvent* event) = 0;
    virtual void emitCommand(core::CommandId command) = 0;
    virtual void emitTypeAhead(const QString& typed) = 0;
    /// True when Left/Right move the cursor between columns of names (the multi-column list); false for the
    /// table, where they are file-manager commands.
    virtual bool horizontalMovesCursor() const = 0;
};

/// The panel's selection and keyboard behaviour, shared by every view that shows a PanelTableModel:
/// Windows-style marking (Ctrl/Shift+click, Shift+arrows), type-ahead jump, command dispatch and the
/// file drag. Written once so the detailed table and the "Breve" columns can never drift apart.
class PanelViewLogic {
public:
    explicit PanelViewLogic(PanelViewHost& host) : m_host(host) {}

    /// The whole keyboard story. The caller has nothing to do for the event afterwards.
    void keyPress(QKeyEvent* event);

    /// Call before the base-class press handler / after the base-class release handler's decision.
    /// `clicked` is the index under the pointer (invalid on empty space).
    void mousePressed(QMouseEvent* event, const QModelIndex& clicked);
    void mouseReleased(QMouseEvent* event);

    /// Starts a drag of the marked rows (or the current row) as file URLs; clears the marks once handed over.
    void startDrag();
    /// Copy or Move for a drop, the way Explorer decides: Ctrl forces Copy, Shift forces Move, otherwise Move
    /// within one drive and Copy across drives.
    Qt::DropAction chooseDropAction(const QMimeData* data, const QModelIndex& over) const;

    void markRange(int fromRow, int toRow, bool keepExisting);
    void setAnchorRow(int row) { m_anchorRow = row; }

private:
    bool handleTypeAhead(QKeyEvent* event);

    PanelViewHost& m_host;
    input::KeyDispatcher m_dispatcher;
    QString m_typeAhead;
    QElapsedTimer m_typeAheadClock;
    int m_anchorRow = -1;
    int m_pressRow = -1;
    Qt::KeyboardModifiers m_pressModifiers;
};

} // namespace rc::ui
