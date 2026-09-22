// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/PanelItemDelegate.h"
#include "ui/PanelTableModel.h"

#include <QPainter>

namespace rc::ui {

PanelItemDelegate::PanelItemDelegate(QObject* parent) : QStyledItemDelegate(parent) {}

void PanelItemDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option,
                               const QModelIndex& index) const {
    const auto* model = qobject_cast<const PanelTableModel*>(index.model());
    const bool marked = model && model->isMarked(index.row());
    const bool isCursorRow = option.state & QStyle::State_Selected;

    QColor background = m_theme.panelBackground;
    QColor foreground = index.column() == PanelTableModel::NameColumn
        ? (model && model->entryAt(index.row()).isDir ? m_theme.dirForeground : m_theme.panelForeground)
        : m_theme.panelForeground;

    if (marked) {
        foreground = m_theme.selectionBackground; // yellow text marks the file, panel bg stays
    }
    if (isCursorRow) {
        background = m_theme.selectionBackground;
        foreground = m_theme.selectionForeground;
    }

    painter->save();
    painter->fillRect(option.rect, background);
    painter->setPen(foreground);
    painter->setFont(m_theme.monospaceFont);

    const QString text = index.data(Qt::DisplayRole).toString();
    const QRect textRect = option.rect.adjusted(4, 0, -4, 0);
    painter->drawText(textRect, Qt::AlignVCenter | Qt::AlignLeft, text);
    painter->restore();
}

QSize PanelItemDelegate::sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const {
    QFontMetrics metrics(m_theme.monospaceFont);
    return QSize(option.rect.width(), metrics.height() + 6);
}

} // namespace rc::ui
