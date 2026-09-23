// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/CommandLineWidget.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>

namespace rc::ui {

CommandLineWidget::CommandLineWidget(QWidget* parent) : QWidget(parent) {
    m_promptLabel = new QLabel(this);
    m_entry = new QLineEdit(this);
    m_entry->setFrame(false);

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(4, 2, 4, 2);
    layout->addWidget(m_promptLabel);
    layout->addWidget(m_entry, 1);

    connect(m_entry, &QLineEdit::returnPressed, this, [this]() {
        const QString command = m_entry->text();
        if (command.trimmed().isEmpty())
            return;
        emit commandEntered(command);
        m_entry->clear();
    });
}

void CommandLineWidget::setPrompt(const QString& path) {
    m_promptLabel->setText(path + QStringLiteral("> "));
}

void CommandLineWidget::setTheme(const Theme& theme) {
    const QString style = QStringLiteral("background-color: %1; color: %2;")
                               .arg(theme.panelBackground.name(), theme.panelForeground.name());
    setStyleSheet(style);
    m_promptLabel->setFont(theme.monospaceFont);
    m_entry->setFont(theme.monospaceFont);
    m_entry->setStyleSheet(style);
}

} // namespace rc::ui
