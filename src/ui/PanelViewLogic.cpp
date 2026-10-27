// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/PanelViewLogic.h"
#include "ui/PanelTableModel.h"

#include <QAbstractItemView>
#include <QDrag>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QStorageInfo>
#include <QUrl>

namespace rc::ui {

using core::CommandId;

namespace {
PanelTableModel* panelModelOf(QAbstractItemView* view) {
    return qobject_cast<PanelTableModel*>(view->model());
}
} // namespace

void PanelViewLogic::markRange(int fromRow, int toRow, bool keepExisting) {
    auto* model = panelModelOf(m_host.itemView());
    if (!model || fromRow < 0 || toRow < 0)
        return;
    if (!keepExisting)
        model->clearMarks();
    for (int row = qMin(fromRow, toRow); row <= qMax(fromRow, toRow); ++row) {
        if (row < model->rowCount() && !model->entryAt(row).isParentDir) // ".." is never a target
            model->setMarked(row, true);
    }
}

bool PanelViewLogic::handleTypeAhead(QKeyEvent* event) {
    QAbstractItemView* view = m_host.itemView();
    auto* model = panelModelOf(view);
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
    m_host.emitTypeAhead(m_typeAhead);

    // Same letter pressed repeatedly ("aaa") cycles through the entries starting with it.
    bool allSame = m_typeAhead.size() > 1;
    for (const QChar c : m_typeAhead)
        allSame = allSame && c.toLower() == m_typeAhead.at(0).toLower();
    const QString needle = allSame ? m_typeAhead.left(1) : m_typeAhead;
    const int count = model->rowCount();
    const int current = view->currentIndex().row();
    const int begin = current < 0 ? 0 : (allSame ? current + 1 : current);
    for (int i = 0; i < count; ++i) {
        const int row = (begin + i) % count;
        const auto& entry = model->entryAt(row);
        if (entry.isParentDir)
            continue;
        if (entry.name.startsWith(needle, Qt::CaseInsensitive)) {
            view->setCurrentIndex(model->index(row, 0));
            view->scrollTo(model->index(row, 0));
            m_anchorRow = row;
            break;
        }
    }
    return true; // consumed even when nothing matched, so stray letters never trigger anything else
}

void PanelViewLogic::keyPress(QKeyEvent* event) {
    QAbstractItemView* view = m_host.itemView();
    if (handleTypeAhead(event)) {
        event->accept();
        return;
    }
    // Shift + movement key extends the marked run from the anchor, like Explorer.
    const int key = event->key();
    const bool horizontal = m_host.horizontalMovesCursor() && (key == Qt::Key_Left || key == Qt::Key_Right);
    const bool isMovementKey = key == Qt::Key_Up || key == Qt::Key_Down || key == Qt::Key_PageUp || key == Qt::Key_PageDown
                               || key == Qt::Key_Home || key == Qt::Key_End || horizontal;
    if (isMovementKey && (event->modifiers() & Qt::ShiftModifier)) {
        const int before = view->currentIndex().row();
        if (m_anchorRow < 0)
            m_anchorRow = before;
        QKeyEvent plain(event->type(), key, event->modifiers() & ~Qt::ShiftModifier);
        m_host.baseKeyPress(&plain);
        markRange(m_anchorRow, view->currentIndex().row(), /*keepExisting=*/event->modifiers() & Qt::ControlModifier);
        event->accept();
        return;
    }
    if (isMovementKey && event->modifiers() == Qt::NoModifier) {
        m_host.baseKeyPress(event);
        m_anchorRow = view->currentIndex().row(); // a plain move restarts the range; existing marks stay (NC-style)
        return;
    }

    const auto command = m_dispatcher.resolve(QKeySequence(event->key() | event->modifiers()));
    if (!command) {
        m_host.baseKeyPress(event);
        return;
    }

    // Pure cursor-movement commands: let Qt's own, already-correct navigation handle them (that's exactly
    // what QAbstractItemView is for) instead of reimplementing row movement by hand.
    switch (*command) {
    case CommandId::MoveSelectionUp:
    case CommandId::MoveSelectionDown:
    case CommandId::MoveSelectionHome:
    case CommandId::MoveSelectionEnd:
    case CommandId::MoveSelectionPageUp:
    case CommandId::MoveSelectionPageDown:
        m_host.baseKeyPress(event);
        return;
    default:
        break;
    }

    event->accept();
    m_host.emitCommand(*command);
}

void PanelViewLogic::mousePressed(QMouseEvent* event, const QModelIndex& clicked) {
    m_pressRow = -1;
    m_pressModifiers = event->modifiers();
    auto* panelModel = panelModelOf(m_host.itemView());
    const bool ctrl = event->modifiers() & Qt::ControlModifier;
    const bool shift = event->modifiers() & Qt::ShiftModifier;
    if (!panelModel)
        return;
    if (clicked.isValid() && (ctrl || shift)) {
        m_pressRow = clicked.row(); // applied on release, unless it turns into a drag
    } else if (!ctrl && !shift) {
        // Plain click (on a row or on empty space): selection starts over, like Explorer.
        panelModel->clearMarks();
        m_anchorRow = clicked.isValid() ? clicked.row() : -1;
    }
}

void PanelViewLogic::mouseReleased(QMouseEvent* event) {
    if (event->button() != Qt::LeftButton || m_pressRow < 0)
        return;
    QAbstractItemView* view = m_host.itemView();
    if (auto* panelModel = panelModelOf(view)) {
        const bool ctrl = m_pressModifiers & Qt::ControlModifier;
        const bool shift = m_pressModifiers & Qt::ShiftModifier;
        if (shift) {
            markRange(m_anchorRow >= 0 ? m_anchorRow : view->currentIndex().row(), m_pressRow, /*keepExisting=*/ctrl);
        } else if (ctrl && !panelModel->entryAt(m_pressRow).isParentDir) {
            panelModel->toggleMarked(m_pressRow);
            m_anchorRow = m_pressRow;
        }
    }
    m_pressRow = -1;
}

void PanelViewLogic::startDrag() {
    QAbstractItemView* view = m_host.itemView();
    auto* panelModel = panelModelOf(view);
    if (!panelModel)
        return;
    // What travels: every marked row when the dragged row is one of them, otherwise just the dragged row.
    const int dragged = view->currentIndex().row();
    QVector<int> rows;
    if (dragged >= 0 && panelModel->isMarked(dragged)) {
        for (int r = 0; r < panelModel->rowCount(); ++r) {
            if (panelModel->isMarked(r))
                rows.push_back(r);
        }
    } else if (dragged >= 0) {
        rows.push_back(dragged);
    }
    QMimeData* mime = panelModel->mimeDataForRows(rows);
    if (!mime)
        return;

    auto* drag = new QDrag(view);
    drag->setMimeData(mime);
    const QString label = mime->urls().size() == 1 ? mime->urls().first().fileName()
                                                   : QObject::tr("%1 elementos").arg(mime->urls().size());
    QFontMetrics metrics(view->font());
    QPixmap pixmap(metrics.horizontalAdvance(label) + 20, metrics.height() + 10);
    pixmap.fill(QColor(0x26, 0x4F, 0x78));
    {
        QPainter painter(&pixmap);
        painter.setPen(Qt::white);
        painter.drawText(pixmap.rect(), Qt::AlignCenter, label);
    }
    drag->setPixmap(pixmap);
    // Copy is the offered default: the target (another panel, Explorer...) picks Move/Copy from the keys.
    const Qt::DropAction result = drag->exec(Qt::CopyAction | Qt::MoveAction, Qt::CopyAction);
    if (result != Qt::IgnoreAction)
        panelModel->clearMarks(); // the selection has been handed over
}

Qt::DropAction PanelViewLogic::chooseDropAction(const QMimeData* data, const QModelIndex& over) const {
    const Qt::KeyboardModifiers mods = QGuiApplication::keyboardModifiers();
    if (mods & Qt::ControlModifier)
        return Qt::CopyAction;
    if (mods & Qt::ShiftModifier)
        return Qt::MoveAction;

    auto* panelModel = panelModelOf(m_host.itemView());
    QString source;
    if (data) {
        for (const QUrl& url : data->urls()) {
            if (url.isLocalFile()) {
                source = url.toLocalFile();
                break;
            }
        }
    }
    if (!panelModel || source.isEmpty())
        return Qt::CopyAction;
    const QString destination = panelModel->dropTargetDirectory(over);
    // Same drive => Move, another drive => Copy (what Explorer does). Compared by drive root.
    const QString sourceRoot = QStorageInfo(source).rootPath();
    const QString destinationRoot = QStorageInfo(destination).rootPath();
    return !sourceRoot.isEmpty() && sourceRoot == destinationRoot ? Qt::MoveAction : Qt::CopyAction;
}

} // namespace rc::ui
