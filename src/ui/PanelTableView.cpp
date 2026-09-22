// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/PanelTableView.h"

#include <QHeaderView>
#include <QKeyEvent>

namespace rc::ui {

using core::CommandId;

PanelTableView::PanelTableView(QWidget* parent) : QTableView(parent) {
    setSelectionBehavior(QAbstractItemView::SelectRows);
    setSelectionMode(QAbstractItemView::SingleSelection);
    setShowGrid(false);
    setFocusPolicy(Qt::StrongFocus);
    horizontalHeader()->setStretchLastSection(false);
    verticalHeader()->setVisible(false);
}

void PanelTableView::keyPressEvent(QKeyEvent* event) {
    const auto command = m_dispatcher.resolve(QKeySequence(event->key() | event->modifiers()));
    if (!command) {
        QTableView::keyPressEvent(event);
        return;
    }

    // Pure cursor-movement commands: let QTableView's own, already-correct navigation
    // handle them (that's exactly what QAbstractItemView is for) instead of
    // reimplementing row movement by hand.
    switch (*command) {
    case CommandId::MoveSelectionUp:
    case CommandId::MoveSelectionDown:
    case CommandId::MoveSelectionHome:
    case CommandId::MoveSelectionEnd:
    case CommandId::MoveSelectionPageUp:
    case CommandId::MoveSelectionPageDown:
        QTableView::keyPressEvent(event);
        return;
    default:
        break;
    }

    event->accept();
    emit commandRequested(*command);
}

void PanelTableView::focusInEvent(QFocusEvent* event) {
    QTableView::focusInEvent(event);
    emit focusReceived();
}

} // namespace rc::ui
