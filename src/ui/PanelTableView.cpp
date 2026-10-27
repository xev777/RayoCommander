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

void PanelTableView::markRange(int fromRow, int toRow, bool keepExisting) {
    auto* model = qobject_cast<PanelTableModel*>(this->model());
    if (!model || fromRow < 0 || toRow < 0)
        return;
    if (!keepExisting)
        model->clearMarks();
    for (int row = qMin(fromRow, toRow); row <= qMax(fromRow, toRow); ++row) {
        if (row < model->rowCount() && !model->entryAt(row).isParentDir) // ".." is never a target
            model->setMarked(row, true);
    }
}

bool PanelTableView::handleTypeAhead(QKeyEvent* event) {
    auto* model = qobject_cast<PanelTableModel*>(this->model());
    if (!model || model->rowCount() == 0)
        return false;
    const Qt::KeyboardModifiers mods = event->modifiers() & ~Qt::KeypadModifier;
    if (mods != Qt::NoModifier && mods != Qt::ShiftModifier)
        return false; // Ctrl/Alt combinations are shortcuts, not text
    const QString text = event->text();
    if (text.size() != 1 || !text.at(0).isPrint())
        return false;

    const bool active = m_typeAheadClock.isValid() && m_typeAheadClock.elapsed() <= 1000 && !m_typeAhead.isEmpty();
    if (text.at(0) == QLatin1Char(' ') && !active)
        return false; // a lone Space is the "mark" key, not the start of a name
    if (!active)
        m_typeAhead.clear();
    m_typeAhead += text;
    m_typeAheadClock.restart();
    emit typeAheadChanged(m_typeAhead);

    // Same letter pressed repeatedly ("aaa") cycles through the entries starting with it.
    bool allSame = m_typeAhead.size() > 1;
    for (const QChar c : m_typeAhead)
        allSame = allSame && c.toLower() == m_typeAhead.at(0).toLower();
    const QString needle = allSame ? m_typeAhead.left(1) : m_typeAhead;
    const int count = model->rowCount();
    const int current = currentIndex().row();
    const int begin = current < 0 ? 0 : (allSame ? current + 1 : current);
    for (int i = 0; i < count; ++i) {
        const int row = (begin + i) % count;
        const auto& entry = model->entryAt(row);
        if (entry.isParentDir)
            continue;
        if (entry.name.startsWith(needle, Qt::CaseInsensitive)) {
            setCurrentIndex(model->index(row, 0));
            scrollTo(model->index(row, 0));
            m_anchorRow = row;
            break;
        }
    }
    return true; // consumed even when nothing matched, so stray letters never trigger anything else
}

void PanelTableView::keyPressEvent(QKeyEvent* event) {
    if (handleTypeAhead(event)) {
        event->accept();
        return;
    }
    // Shift + movement key extends the marked run from the anchor, like Explorer.
    const int key = event->key();
    const bool isMovementKey = key == Qt::Key_Up || key == Qt::Key_Down || key == Qt::Key_PageUp || key == Qt::Key_PageDown
                               || key == Qt::Key_Home || key == Qt::Key_End;
    if (isMovementKey && (event->modifiers() & Qt::ShiftModifier)) {
        const int before = currentIndex().row();
        if (m_anchorRow < 0)
            m_anchorRow = before;
        QKeyEvent plain(event->type(), key, event->modifiers() & ~Qt::ShiftModifier);
        QTableView::keyPressEvent(&plain);
        markRange(m_anchorRow, currentIndex().row(), /*keepExisting=*/event->modifiers() & Qt::ControlModifier);
        event->accept();
        return;
    }
    if (isMovementKey && event->modifiers() == Qt::NoModifier) {
        QTableView::keyPressEvent(event);
        m_anchorRow = currentIndex().row(); // a plain move restarts the range; existing marks stay (NC-style)
        return;
    }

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
        m_pressRow = -1;
        m_pressModifiers = event->modifiers();
        const QModelIndex clicked = indexAt(event->pos());
        auto* panelModel = qobject_cast<PanelTableModel*>(this->model());
        const bool ctrl = event->modifiers() & Qt::ControlModifier;
        const bool shift = event->modifiers() & Qt::ShiftModifier;
        if (panelModel) {
            if (clicked.isValid() && (ctrl || shift)) {
                m_pressRow = clicked.row(); // applied on release, unless it turns into a marquee drag
            } else if (!ctrl && !shift) {
                // Plain click (on a row or on empty space): selection starts over, like Explorer.
                panelModel->clearMarks();
                m_anchorRow = clicked.isValid() ? clicked.row() : -1;
            }
        }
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

    if (event->button() == Qt::LeftButton && m_pressRow >= 0) {
        if (auto* panelModel = qobject_cast<PanelTableModel*>(this->model())) {
            const bool ctrl = m_pressModifiers & Qt::ControlModifier;
            const bool shift = m_pressModifiers & Qt::ShiftModifier;
            if (shift) {
                markRange(m_anchorRow >= 0 ? m_anchorRow : currentIndex().row(), m_pressRow, /*keepExisting=*/ctrl);
            } else if (ctrl && !panelModel->entryAt(m_pressRow).isParentDir) {
                panelModel->toggleMarked(m_pressRow);
                m_anchorRow = m_pressRow;
            }
        }
        m_pressRow = -1;
    }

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
