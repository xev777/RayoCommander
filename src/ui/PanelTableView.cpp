// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/PanelTableView.h"
#include "ui/PanelTableModel.h"

#include <QApplication>
#include <QContextMenuEvent>
#include <QHeaderView>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QRubberBand>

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

void PanelTableView::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        m_dragOrigin = event->pos();
        m_dragging = false;
        m_marksBeforeDrag.clear();
        if (auto* model = qobject_cast<PanelTableModel*>(this->model())) {
            for (int row = 0; row < model->rowCount(); ++row) {
                if (model->isMarked(row))
                    m_marksBeforeDrag.insert(row);
            }
        }
    }
    QTableView::mousePressEvent(event);
}

void PanelTableView::mouseMoveEvent(QMouseEvent* event) {
    if ((event->buttons() & Qt::LeftButton) && !m_dragOrigin.isNull()) {
        if (!m_dragging
            && (event->pos() - m_dragOrigin).manhattanLength() >= QApplication::startDragDistance()) {
            m_dragging = true;
            if (!m_rubberBand)
                m_rubberBand = new QRubberBand(QRubberBand::Rectangle, viewport());
            m_rubberBand->setGeometry(QRect(m_dragOrigin, QSize()));
            m_rubberBand->show();
        }
        if (m_dragging) {
            const QRect rect = QRect(m_dragOrigin, event->pos()).normalized();
            m_rubberBand->setGeometry(rect);
            updateMarksForRubberBand(rect, event->modifiers() & Qt::ControlModifier);
            return;
        }
    }
    QTableView::mouseMoveEvent(event);
}

void PanelTableView::mouseReleaseEvent(QMouseEvent* event) {
    const bool wasDragging = m_dragging;
    m_dragging = false;
    m_dragOrigin = QPoint();
    if (m_rubberBand)
        m_rubberBand->hide();

    if (wasDragging)
        return; // a real marquee drag isn't also a click that should move the cursor row

    QTableView::mouseReleaseEvent(event);
}

void PanelTableView::contextMenuEvent(QContextMenuEvent* event) {
    // Right-clicking a row moves the cursor there first (standard file-manager UX), so
    // whatever the menu's actions do (Ver, Propiedades, ...) act on the row the user
    // actually right-clicked, not wherever the cursor happened to be already.
    const QModelIndex index = indexAt(event->pos());
    if (index.isValid())
        setCurrentIndex(index);
    if (!hasFocus())
        setFocus();
    emit contextMenuRequested(event->globalPos());
}

void PanelTableView::updateMarksForRubberBand(const QRect& rect, bool addToExisting) {
    auto* model = qobject_cast<PanelTableModel*>(this->model());
    if (!model)
        return;

    QSet<int> spanned;
    for (int row = 0; row < model->rowCount(); ++row) {
        const QRect rowRect = visualRect(model->index(row, 0));
        if (rowRect.bottom() >= rect.top() && rowRect.top() <= rect.bottom())
            spanned.insert(row);
    }

    for (int row = 0; row < model->rowCount(); ++row) {
        // ".." can't be marked for an operation (see selectedPaths()) -- a rubber-band
        // drag that merely passes over it shouldn't mark it either.
        const bool shouldBeMarked = !model->entryAt(row).isParentDir
            && (spanned.contains(row) || (addToExisting && m_marksBeforeDrag.contains(row)));
        if (model->isMarked(row) != shouldBeMarked)
            model->setMarked(row, shouldBeMarked);
    }
}

} // namespace rc::ui
