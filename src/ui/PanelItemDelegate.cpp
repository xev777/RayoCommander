// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/PanelItemDelegate.h"
#include "ui/PanelTableModel.h"

#include <QDir>
#include <QFileInfo>
#include <QPainter>

#include <algorithm>

namespace rc::ui {

PanelItemDelegate::PanelItemDelegate(QObject* parent) : QStyledItemDelegate(parent) {}

void PanelItemDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option,
                               const QModelIndex& index) const {
    const auto* model = qobject_cast<const PanelTableModel*>(index.model());
    const bool marked = model && model->isMarked(index.row());
    const bool isCursorRow = option.state & QStyle::State_Selected;

    QColor background = m_theme.panelBackground;
    QColor foreground = m_theme.panelForeground;

    if (model) {
        const auto& entry = model->entryAt(index.row());
        // Attribute coloring across the whole row (not just the Name column) --
        // matches the original Norton Commander's own file-attribute coloring, and
        // makes a system/hidden file obvious at a glance regardless of which column
        // catches the eye first.
        if (entry.isSystem)
            foreground = m_theme.systemForeground;
        else if (entry.isHidden)
            foreground = m_theme.hiddenForeground;
        else if (index.column() == PanelTableModel::NameColumn && entry.isDir)
            foreground = m_theme.dirForeground;
    }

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
    painter->setFont(effectiveFont());

    const int padding = m_compact ? 2 : 4;
    QRect textRect = option.rect.adjusted(padding, 0, -padding, 0);

    if (m_theme.showIcons && model && index.column() == PanelTableModel::NameColumn) {
        const auto& entry = model->entryAt(index.row());
        const QString fullPath = QDir(model->currentPath()).filePath(entry.name);
        const QIcon icon = m_iconProvider.icon(QFileInfo(fullPath));
        constexpr int kIconSize = 16;
        const QRect iconRect(textRect.left(), option.rect.top() + (option.rect.height() - kIconSize) / 2,
                              kIconSize, kIconSize);
        icon.paint(painter, iconRect);
        textRect.setLeft(iconRect.right() + 6);
    }

    const QString text = index.data(Qt::DisplayRole).toString();
    painter->drawText(textRect, Qt::AlignVCenter | Qt::AlignLeft, text);
    painter->restore();
}

QSize PanelItemDelegate::sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const {
    QFontMetrics metrics(effectiveFont());
    const int iconSize = m_compact ? 14 : 16;
    const int contentHeight = m_theme.showIcons ? std::max(metrics.height(), iconSize) : metrics.height();
    return QSize(option.rect.width(), contentHeight + (m_compact ? 3 : 6));
}

QFont PanelItemDelegate::effectiveFont() const {
    if (!m_compact)
        return m_theme.monospaceFont;
    QFont font = m_theme.monospaceFont;
    // clamp rather than blindly subtract: a theme whose base size is already small (or a
    // custom-loaded bitmap font that only renders cleanly at specific sizes) shouldn't be
    // shrunk into illegibility or a fallback-font mismatch.
    font.setPointSize(std::max(7, font.pointSize() - 2));
    return font;
}

} // namespace rc::ui
