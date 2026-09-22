// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/FunctionKeyBar.h"

#include <QMouseEvent>
#include <QPainter>

namespace rc::ui {

using core::CommandId;

FunctionKeyBar::FunctionKeyBar(QWidget* parent) : QWidget(parent) {
    m_slots = { {
        { tr("Ayuda"), CommandId::OpenHelp },
        { tr("Menú"), CommandId::UserMenu },
        { tr("Ver"), CommandId::OpenViewer },
        { tr("Editar"), CommandId::OpenEditor },
        { tr("Copiar"), CommandId::CopySelected },
        { tr("Mover"), CommandId::MoveSelected },
        { tr("CrearDir"), CommandId::CreateDirectory },
        { tr("Borrar"), CommandId::DeleteSelected },
        { tr("MenúApp"), CommandId::ToggleAppMenu },
        { tr("Salir"), CommandId::Quit },
    } };
    setFixedHeight(28);
}

void FunctionKeyBar::setTheme(const Theme& theme) {
    m_theme = theme;
    update();
}

QSize FunctionKeyBar::sizeHint() const {
    return QSize(600, 28);
}

void FunctionKeyBar::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.fillRect(rect(), m_theme.menuBackground);
    painter.setFont(m_theme.monospaceFont);

    const int slotWidth = width() / static_cast<int>(m_slots.size());
    for (int i = 0; i < static_cast<int>(m_slots.size()); ++i) {
        const QRect slotRect(i * slotWidth, 0, slotWidth, height());
        const bool enabled = m_slots[i].command.has_value();

        // Dimmed = darkened menu foreground, not inactivePanelBorder: that color equals
        // menuBackground in the Classic theme, which made unimplemented F-keys invisible.
        painter.setPen(enabled ? m_theme.menuForeground : m_theme.menuForeground.darker(220));
        const QString number = QStringLiteral("F%1").arg(i + 1);
        painter.drawText(slotRect.adjusted(2, 0, -2, 0), Qt::AlignLeft | Qt::AlignVCenter,
                          number + QLatin1Char(' ') + m_slots[i].label);
    }
}

void FunctionKeyBar::mousePressEvent(QMouseEvent* event) {
    const int slotWidth = width() / static_cast<int>(m_slots.size());
    const int index = event->pos().x() / std::max(slotWidth, 1);
    if (index >= 0 && index < static_cast<int>(m_slots.size()) && m_slots[index].command)
        emit commandRequested(*m_slots[index].command);
}

} // namespace rc::ui
