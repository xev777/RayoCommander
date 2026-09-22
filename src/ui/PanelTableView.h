// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/CommandId.h"
#include "input/KeyDispatcher.h"

#include <QTableView>

namespace rc::ui {

/// Routes every key press through input::KeyDispatcher instead of hardcoding
/// `if (event->key() == Qt::Key_F5)` checks, so the keymap stays centrally defined and
/// testable. Emits commandRequested for MainWindow to actually execute -- this view
/// never runs a copy/navigation command itself, it only recognizes what was asked for.
class PanelTableView : public QTableView {
    Q_OBJECT
public:
    explicit PanelTableView(QWidget* parent = nullptr);

signals:
    void commandRequested(rc::core::CommandId command);
    void focusReceived();

protected:
    void keyPressEvent(QKeyEvent* event) override;
    void focusInEvent(QFocusEvent* event) override;

private:
    input::KeyDispatcher m_dispatcher;
};

} // namespace rc::ui
