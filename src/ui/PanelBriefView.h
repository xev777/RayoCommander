// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/CommandId.h"
#include "ui/PanelViewLogic.h"

#include <QListView>

class QDragMoveEvent;
class QDropEvent;

namespace rc::ui {

/// The "Breve" panel view: names only, flowing top-to-bottom and then into the next column, like Total
/// Commander's brief mode -- many more files on screen at once than the detailed table. It shows the same
/// PanelTableModel (its Name column) and shares the table's selection model, so cursor, marks and every
/// operation behave identically; keyboard, selection and drag & drop come from the shared PanelViewLogic.
class PanelBriefView : public QListView, public PanelViewHost {
    Q_OBJECT
public:
    explicit PanelBriefView(QWidget* parent = nullptr);

    /// Width of one column of names and the height of a row (taken from the delegate by the window).
    void setCellSize(int columnWidth, int rowHeight);

signals:
    void typeAheadChanged(const QString& typed);
    void commandRequested(rc::core::CommandId command);
    void focusReceived();
    void contextMenuRequested(const QPoint& globalPos);

protected:
    void keyPressEvent(QKeyEvent* event) override;
    void focusInEvent(QFocusEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void startDrag(Qt::DropActions supportedActions) override;
    void dragMoveEvent(QDragMoveEvent* event) override;
    void dropEvent(QDropEvent* event) override;

    // PanelViewHost
    QAbstractItemView* itemView() override { return this; }
    void baseKeyPress(QKeyEvent* event) override { QListView::keyPressEvent(event); }
    void emitCommand(core::CommandId command) override { emit commandRequested(command); }
    void emitTypeAhead(const QString& typed) override { emit typeAheadChanged(typed); }
    bool horizontalMovesCursor() const override { return true; }

private:
    PanelViewLogic m_logic{ *this };
};

} // namespace rc::ui
