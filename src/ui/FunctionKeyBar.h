// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/CommandId.h"
#include "ui/theme/Theme.h"

#include <QWidget>
#include <array>
#include <optional>

namespace rc::ui {

/// The classic F1-F10 label strip along the bottom of the window. Commands not yet
/// implemented in the vertical slice (Help, View, Edit, ...) are still shown -- matching
/// the authentic look -- but rendered dimmed and are no-ops until their phase lands.
class FunctionKeyBar : public QWidget {
    Q_OBJECT
public:
    explicit FunctionKeyBar(QWidget* parent = nullptr);

    void setTheme(const Theme& theme);

signals:
    void commandRequested(rc::core::CommandId command);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    QSize sizeHint() const override;
    bool event(QEvent* event) override;

private:
    struct Slot {
        QString label;
        std::optional<core::CommandId> command;
        QString tooltip;
    };

    int slotIndexAt(const QPoint& pos) const;

    std::array<Slot, 10> m_slots;
    Theme m_theme;
};

} // namespace rc::ui
