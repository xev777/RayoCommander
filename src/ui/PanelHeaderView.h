// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QColor>
#include <QHeaderView>

namespace rc::ui {

/// Column header of the file panels. Draws its own, clearly visible sort arrow (the style's one nearly
/// vanishes on dark themes) in the color given by the theme.
class PanelHeaderView : public QHeaderView {
public:
    explicit PanelHeaderView(Qt::Orientation orientation, QWidget* parent = nullptr) : QHeaderView(orientation, parent) {}
    void setArrowColor(const QColor& color) { m_arrowColor = color; viewport()->update(); }

protected:
    void paintSection(QPainter* painter, const QRect& rect, int logicalIndex) const override;

private:
    QColor m_arrowColor{ Qt::white };
};

} // namespace rc::ui
