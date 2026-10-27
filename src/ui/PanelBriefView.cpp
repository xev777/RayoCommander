// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/PanelBriefView.h"
#include "ui/PanelTableModel.h"

#include <QContextMenuEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QKeyEvent>
#include <QMouseEvent>

namespace rc::ui {

PanelBriefView::PanelBriefView(QWidget* parent) : QListView(parent) {
    setViewMode(QListView::ListMode);
    setFlow(QListView::TopToBottom);
    setWrapping(true);                    // when a column is full, continue in the next one
    setResizeMode(QListView::Adjust);     // re-flow when the panel is resized
    setUniformItemSizes(true);
    setSpacing(0);
    setModelColumn(PanelTableModel::NameColumn);
    setSelectionMode(QAbstractItemView::SingleSelection);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setDragEnabled(true);
    setAcceptDrops(true);
    setDropIndicatorShown(true);
    setDragDropMode(QAbstractItemView::DragDrop);
    setDefaultDropAction(Qt::MoveAction);
    setFocusPolicy(Qt::StrongFocus);
    setTextElideMode(Qt::ElideRight);
}

void PanelBriefView::setCellSize(int columnWidth, int rowHeight) {
    setGridSize(QSize(columnWidth, rowHeight));
}

void PanelBriefView::keyPressEvent(QKeyEvent* event) {
    m_logic.keyPress(event);
}

void PanelBriefView::focusInEvent(QFocusEvent* event) {
    QListView::focusInEvent(event);
    emit focusReceived();
}

void PanelBriefView::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton)
        m_logic.mousePressed(event, indexAt(event->pos()));
    QListView::mousePressEvent(event);
}

void PanelBriefView::mouseReleaseEvent(QMouseEvent* event) {
    m_logic.mouseReleased(event);
    QListView::mouseReleaseEvent(event);
}

void PanelBriefView::startDrag(Qt::DropActions) {
    m_logic.startDrag();
}

void PanelBriefView::dragMoveEvent(QDragMoveEvent* event) {
    QListView::dragMoveEvent(event);
    if (event->isAccepted()) {
        event->setDropAction(m_logic.chooseDropAction(event->mimeData(), indexAt(event->position().toPoint())));
        event->accept();
    }
}

void PanelBriefView::dropEvent(QDropEvent* event) {
    event->setDropAction(m_logic.chooseDropAction(event->mimeData(), indexAt(event->position().toPoint())));
    QListView::dropEvent(event);
}

void PanelBriefView::contextMenuEvent(QContextMenuEvent* event) {
    const QModelIndex index = indexAt(event->pos());
    if (index.isValid())
        setCurrentIndex(index);
    if (!hasFocus())
        setFocus();
    emit contextMenuRequested(event->globalPos());
}

} // namespace rc::ui
