// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/PanelHeaderView.h"

#include <QPainter>
#include <QPolygon>

namespace rc::ui {

void PanelHeaderView::paintSection(QPainter* painter, const QRect& rect, int logicalIndex) const {
    painter->save();
    QHeaderView::paintSection(painter, rect, logicalIndex);
    painter->restore();
    if (!rect.isValid() || logicalIndex != sortIndicatorSection())
        return;
    const bool up = sortIndicatorOrder() == Qt::AscendingOrder;
    const int size = 9;
    const int x = rect.right() - size - 6;
    const int y = rect.center().y() - size / 4;
    QPolygon arrow;
    if (up)
        arrow << QPoint(x, y + size / 2) << QPoint(x + size, y + size / 2) << QPoint(x + size / 2, y - size / 3);
    else
        arrow << QPoint(x, y - size / 3) << QPoint(x + size, y - size / 3) << QPoint(x + size / 2, y + size / 2 + size / 6);
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->setPen(Qt::NoPen);
    painter->setBrush(m_arrowColor);
    painter->drawPolygon(arrow);
    painter->restore();
}

} // namespace rc::ui
