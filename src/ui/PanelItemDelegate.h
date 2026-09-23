// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "ui/theme/Theme.h"

#include <QFileIconProvider>
#include <QStyledItemDelegate>

namespace rc::ui {

/// Paints panel cells from the active Theme instead of the platform style, so the
/// Classic theme's retro colors (and later Dark/Light) apply uniformly. Distinguishes:
/// the current-row highlight (cursor position), marked/selected rows (yellow, like NC's
/// Insert-marked files), directories from plain files, and -- like the original Norton
/// Commander's own attribute coloring -- hidden and Windows system-protected files from
/// ordinary ones. Modern (Dark/Light) themes also draw a small file/folder icon in the
/// Name column, Explorer-style; Classic stays pure text.
class PanelItemDelegate : public QStyledItemDelegate {
    Q_OBJECT
public:
    explicit PanelItemDelegate(QObject* parent = nullptr);

    void setTheme(const Theme& theme) { m_theme = theme; }

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override;

private:
    Theme m_theme;
    mutable QFileIconProvider m_iconProvider;
};

} // namespace rc::ui
