// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/CommandId.h"
#include "ui/PanelViewLogic.h"

#include <QPoint>
#include <QSet>
#include <QTableView>

class QRubberBand;
class QDragMoveEvent;
class QDropEvent;

namespace rc::ui {

/// The detailed panel view. Keys go through input::KeyDispatcher (via PanelViewLogic, shared with the
/// multi-column "Breve" view) instead of hardcoding `if (event->key() == Qt::Key_F5)` checks, so the
/// keymap stays centrally defined and testable. Emits commandRequested for MainWindow to execute.
///
/// Also owns the marquee: dragging from the *empty area* beyond the platform's drag threshold marks every
/// row the rectangle spans (Ctrl+drag adds to the existing marks), writing directly into the model's own
/// `marked` bitset -- deliberately not Qt's QItemSelectionModel, which is reserved for the single "cursor
/// row". A press on a row, by contrast, starts a file drag (see PanelViewLogic::startDrag).
class PanelTableView : public QTableView, public PanelViewHost {
    Q_OBJECT
public:
    explicit PanelTableView(QWidget* parent = nullptr);
    /// Re-fits the Name column to the free width (call after showing/hiding other columns).
    void fitNameColumn();
    /// Column widths as text ("<nameCustom>|w0,w1,..", -1 = hidden column) and the way back.
    QString widthsState() const;
    void restoreWidths(const QString& state);

signals:
    /// What has been typed so far for "jump to the file starting with ..." (shown in the status bar).
    void typeAheadChanged(const QString& typed);
    void commandRequested(rc::core::CommandId command);
    void focusReceived();
    void contextMenuRequested(const QPoint& globalPos);

protected:
    void keyPressEvent(QKeyEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void focusInEvent(QFocusEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void startDrag(Qt::DropActions supportedActions) override;
    void dragMoveEvent(QDragMoveEvent* event) override;
    void dropEvent(QDropEvent* event) override;

    // PanelViewHost
    QAbstractItemView* itemView() override { return this; }
    void baseKeyPress(QKeyEvent* event) override { QTableView::keyPressEvent(event); }
    void emitCommand(core::CommandId command) override { emit commandRequested(command); }
    void emitTypeAhead(const QString& typed) override { emit typeAheadChanged(typed); }
    bool horizontalMovesCursor() const override { return false; }

private:
    bool m_nameCustom = false; // the user dragged the Name divider: stop auto-fitting it
    bool m_fitting = false;
    void updateMarksForRubberBand(const QRect& rect, bool addToExisting);

    PanelViewLogic m_logic{ *this };
    QRubberBand* m_rubberBand = nullptr;
    QPoint m_dragOrigin;
    bool m_dragging = false;
    QSet<int> m_marksBeforeDrag;
};

} // namespace rc::ui
