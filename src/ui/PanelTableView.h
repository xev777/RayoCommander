// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/CommandId.h"
#include "input/KeyDispatcher.h"

#include <QPoint>
#include <QSet>
#include <QTableView>

class QRubberBand;

namespace rc::ui {

/// Routes every key press through input::KeyDispatcher instead of hardcoding
/// `if (event->key() == Qt::Key_F5)` checks, so the keymap stays centrally defined and
/// testable. Emits commandRequested for MainWindow to actually execute -- this view
/// never runs a copy/navigation command itself, it only recognizes what was asked for.
///
/// Also owns mouse-drag rubber-band marking: dragging beyond the platform's drag
/// threshold marks every row the rectangle spans (Ctrl+drag adds to the existing marks
/// instead of replacing them), writing directly into the model's own `marked` bitset --
/// deliberately not Qt's built-in QItemSelectionModel, which is reserved for the
/// single "cursor row" (painted via PanelItemDelegate's `isCursorRow`), so the
/// yellow-marked-files look Norton Commander used stays intact.
class PanelTableView : public QTableView {
    Q_OBJECT
public:
    explicit PanelTableView(QWidget* parent = nullptr);

signals:
    void commandRequested(rc::core::CommandId command);
    void focusReceived();
    void contextMenuRequested(const QPoint& globalPos);

protected:
    void keyPressEvent(QKeyEvent* event) override;
    void focusInEvent(QFocusEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;

private:
    void updateMarksForRubberBand(const QRect& rect, bool addToExisting);

    input::KeyDispatcher m_dispatcher;
    QRubberBand* m_rubberBand = nullptr;
    QPoint m_dragOrigin;
    bool m_dragging = false;
    QSet<int> m_marksBeforeDrag;
};

} // namespace rc::ui
