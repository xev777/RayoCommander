// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/UserMenuEditorDialog.h"

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>

namespace rc::ui {

using settings::UserMenuEntry;

UserMenuEditorDialog::UserMenuEditorDialog(settings::AppSettings& settings, QWidget* parent)
    : QDialog(parent), m_settings(settings), m_entries(settings.userMenuEntries()) {
    setWindowTitle(tr("Editar menú de usuario (F12)"));
    setFixedSize(480, 400);

    m_list = new QListWidget(this);
    m_labelEdit = new QLineEdit(this);
    m_labelEdit->setPlaceholderText(tr("Ej: Abrir terminal aquí"));
    m_commandEdit = new QLineEdit(this);
    m_commandEdit->setPlaceholderText(tr("Ej: cmd.exe (se ejecuta en la carpeta del panel activo)"));

    auto* addButton = new QPushButton(tr("Agregar"), this);
    auto* removeButton = new QPushButton(tr("Quitar"), this);
    connect(addButton, &QPushButton::clicked, this, &UserMenuEditorDialog::addEntry);
    connect(removeButton, &QPushButton::clicked, this, &UserMenuEditorDialog::removeSelected);

    auto* form = new QFormLayout;
    form->addRow(tr("Etiqueta:"), m_labelEdit);
    form->addRow(tr("Comando:"), m_commandEdit);

    auto* buttonsRow = new QHBoxLayout;
    buttonsRow->addWidget(addButton);
    buttonsRow->addWidget(removeButton);
    buttonsRow->addStretch();

    auto* dialogButtons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(dialogButtons, &QDialogButtonBox::accepted, this, [this]() {
        save();
        accept();
    });
    connect(dialogButtons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(new QLabel(tr("Entradas:"), this));
    layout->addWidget(m_list, 1);
    layout->addLayout(form);
    layout->addLayout(buttonsRow);
    layout->addWidget(dialogButtons);

    refreshList();
}

void UserMenuEditorDialog::refreshList() {
    m_list->clear();
    for (const UserMenuEntry& entry : m_entries)
        m_list->addItem(QStringLiteral("%1  →  %2").arg(entry.label, entry.command));
}

void UserMenuEditorDialog::addEntry() {
    const QString label = m_labelEdit->text().trimmed();
    const QString command = m_commandEdit->text().trimmed();
    if (label.isEmpty() || command.isEmpty())
        return;
    m_entries.push_back({ label, command });
    m_labelEdit->clear();
    m_commandEdit->clear();
    refreshList();
}

void UserMenuEditorDialog::removeSelected() {
    const int row = m_list->currentRow();
    if (row < 0 || row >= m_entries.size())
        return;
    m_entries.remove(row);
    refreshList();
}

void UserMenuEditorDialog::save() {
    m_settings.setUserMenuEntries(m_entries);
}

} // namespace rc::ui
