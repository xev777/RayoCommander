// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/FunctionKeyBar.h"

#include <QEvent>
#include <QHelpEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QToolTip>

namespace rc::ui {

using core::CommandId;

FunctionKeyBar::FunctionKeyBar(QWidget* parent) : QWidget(parent) {
    m_slots = { {
        { tr("Ayuda"), CommandId::OpenHelp, tr("Referencia de teclas y Acerca de") },
        { tr("Renombrar"), CommandId::QuickRename, tr("Renombrar el elemento actual") },
        { tr("Ver"), CommandId::OpenViewer, tr("Ver el archivo actual (solo lectura)") },
        { tr("Editar"), CommandId::OpenEditor, tr("Editar el archivo actual") },
        { tr("Copiar"), CommandId::CopySelected, tr("Copiar al otro panel los archivos marcados") },
        { tr("Mover"), CommandId::MoveSelected, tr("Mover al otro panel los archivos marcados") },
        { tr("CrearDir"), CommandId::CreateDirectory, tr("Crear una carpeta nueva") },
        { tr("Borrar"), CommandId::DeleteSelected, tr("Enviar a la papelera los archivos marcados") },
        { tr("MenúApp"), CommandId::ToggleAppMenu, tr("Mostrar/ocultar el menú de la aplicación") },
        { tr("Salir"), CommandId::Quit, tr("Salir de RayoCommander") },
    } };
    setFixedHeight(28);
    setMouseTracking(true);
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
    const int index = slotIndexAt(event->pos());
    if (index >= 0 && m_slots[index].command)
        emit commandRequested(*m_slots[index].command);
}

int FunctionKeyBar::slotIndexAt(const QPoint& pos) const {
    const int slotWidth = width() / static_cast<int>(m_slots.size());
    const int index = pos.x() / std::max(slotWidth, 1);
    return (index >= 0 && index < static_cast<int>(m_slots.size())) ? index : -1;
}

bool FunctionKeyBar::event(QEvent* ev) {
    if (ev->type() == QEvent::ToolTip) {
        auto* helpEvent = static_cast<QHelpEvent*>(ev);
        const int index = slotIndexAt(helpEvent->pos());
        if (index >= 0) {
            QToolTip::showText(helpEvent->globalPos(),
                                QStringLiteral("F%1 — %2").arg(index + 1).arg(m_slots[index].tooltip), this);
        } else {
            QToolTip::hideText();
        }
        return true;
    }
    return QWidget::event(ev);
}

} // namespace rc::ui
