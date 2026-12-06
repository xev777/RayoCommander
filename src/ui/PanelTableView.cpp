// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/PanelTableView.h"
#include "ui/PanelHeaderView.h"
#include "ui/PanelTableModel.h"

#include <QApplication>
#include <QContextMenuEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QHeaderView>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QResizeEvent>
#include <QWheelEvent>
#include <QRubberBand>

namespace rc::ui {

PanelTableView::PanelTableView(QWidget* parent) : QTableView(parent) {
    setHorizontalHeader(new PanelHeaderView(Qt::Horizontal, this));
    setSelectionBehavior(QAbstractItemView::SelectRows);
    setSelectionMode(QAbstractItemView::SingleSelection);
    setDragEnabled(true);
    setAcceptDrops(true);
    setDropIndicatorShown(true);
    setDragDropMode(QAbstractItemView::DragDrop);
    setDefaultDropAction(Qt::MoveAction);
    setShowGrid(false);
    setFocusPolicy(Qt::StrongFocus);
    horizontalHeader()->setStretchLastSection(false);
    verticalHeader()->setVisible(false);
    // Every column is resizable by dragging its divider (double-click fits the content), as in Explorer.
    // Until the user touches the Name divider, Name takes the width the other columns leave free.
    horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    horizontalHeader()->setMinimumSectionSize(30);
    connect(horizontalHeader(), &QHeaderView::sectionResized, this, [this](int logical, int, int) {
        if (m_fitting)
            return;
        if (logical == PanelTableModel::NameColumn)
            m_nameCustom = true;
        else
            fitNameColumn();
    });
}

void PanelTableView::fitNameColumn() {
    if (m_nameCustom || !model())
        return;
    int others = 0;
    for (int col = 0; col < model()->columnCount(); ++col) {
        if (col != PanelTableModel::NameColumn && !isColumnHidden(col))
            others += columnWidth(col);
    }
    const int width = qMax(120, viewport()->width() - others);
    if (width != columnWidth(PanelTableModel::NameColumn)) {
        m_fitting = true;
        setColumnWidth(PanelTableModel::NameColumn, width);
        m_fitting = false;
    }
}

QString PanelTableView::widthsState() const {
    QStringList widths;
    for (int col = 0; model() && col < model()->columnCount(); ++col)
        widths << QString::number(isColumnHidden(col) ? -1 : columnWidth(col));
    return QStringLiteral("%1|%2").arg(m_nameCustom ? 1 : 0).arg(widths.join(QLatin1Char(',')));
}

void PanelTableView::restoreWidths(const QString& state) {
    const QStringList parts = state.split(QLatin1Char('|'));
    if (parts.size() != 2 || !model())
        return;
    const QStringList widths = parts[1].split(QLatin1Char(','));
    if (widths.size() != model()->columnCount())
        return;
    m_fitting = true;
    for (int col = 0; col < widths.size(); ++col) {
        const int w = widths[col].toInt();
        if (w >= 20 && w <= 4000 && (col != PanelTableModel::NameColumn || parts[0] == QLatin1String("1")))
            setColumnWidth(col, w);
    }
    m_fitting = false;
    m_nameCustom = parts[0] == QLatin1String("1");
    fitNameColumn();
}

void PanelTableView::wheelEvent(QWheelEvent* event) {
    // Ctrl + wheel changes the size of the panels' letters (like in a browser).
    if (event->modifiers() & Qt::ControlModifier) {
        if (event->angleDelta().y() == 0) {
            event->accept();
            return;
        }
        emit commandRequested(event->angleDelta().y() > 0 ? core::CommandId::PanelFontLarger
                                                          : core::CommandId::PanelFontSmaller);
        event->accept();
        return;
    }
    QTableView::wheelEvent(event);
}

void PanelTableView::resizeEvent(QResizeEvent* event) {
    QTableView::resizeEvent(event);
    fitNameColumn();
}

void PanelTableView::keyPressEvent(QKeyEvent* event) {
    m_logic.keyPress(event);
}

void PanelTableView::focusInEvent(QFocusEvent* event) {
    QTableView::focusInEvent(event);
    emit focusReceived();
}

void PanelTableView::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        const QModelIndex clicked = indexAt(event->pos());
        m_logic.mousePressed(event, clicked);
        // A press on a row may become a file drag (handled by startDrag); the marquee that marks rows
        // only starts from the empty area, as in Explorer.
        m_dragOrigin = clicked.isValid() ? QPoint() : event->pos();
        m_dragging = false;
        m_marksBeforeDrag.clear();
        if (auto* model = qobject_cast<PanelTableModel*>(this->model()); model && !clicked.isValid()) {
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

    m_logic.mouseReleased(event);
    QTableView::mouseReleaseEvent(event);
}

void PanelTableView::startDrag(Qt::DropActions) {
    m_logic.startDrag();
}

void PanelTableView::dragMoveEvent(QDragMoveEvent* event) {
    QTableView::dragMoveEvent(event); // highlights the folder row under the pointer / decides if it can accept
    if (event->isAccepted()) {
        event->setDropAction(m_logic.chooseDropAction(event->mimeData(), indexAt(event->position().toPoint())));
        event->accept();
    }
}

void PanelTableView::dropEvent(QDropEvent* event) {
    event->setDropAction(m_logic.chooseDropAction(event->mimeData(), indexAt(event->position().toPoint())));
    QTableView::dropEvent(event);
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

    QVector<int> toMark, toUnmark;
    for (int row = 0; row < model->rowCount(); ++row) {
        // ".." can't be marked for an operation (see selectedPaths()) -- a rubber-band
        // drag that merely passes over it shouldn't mark it either.
        const bool shouldBeMarked = !model->entryAt(row).isParentDir
            && (spanned.contains(row) || (addToExisting && m_marksBeforeDrag.contains(row)));
        if (model->isMarked(row) != shouldBeMarked)
            (shouldBeMarked ? toMark : toUnmark).append(row);
    }
    model->setMarkedRows(toMark, true);
    model->setMarkedRows(toUnmark, false);
}

} // namespace rc::ui
