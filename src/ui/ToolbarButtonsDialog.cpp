// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/ToolbarButtonsDialog.h"

#include "ui/HelpDialog.h"

#include <QDialogButtonBox>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>

namespace rc::ui {

ToolbarButtonsDialog::ToolbarButtonsDialog(const QVector<Entry>& entries, QWidget* parent) : QDialog(parent) {
    setWindowTitle(tr("Botones de la barra de herramientas"));
    resize(460, 520);

    auto* note = new QLabel(tr("Marca los botones que quieres ver en la barra de herramientas."), this);
    note->setWordWrap(true);

    m_list = new QListWidget(this);
    for (const Entry& entry : entries) {
        auto* item = new QListWidgetItem(entry.icon, entry.label.section(QLatin1Char('\n'), 0, 0), m_list);
        item->setData(Qt::UserRole, entry.key);
        item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable);
        item->setCheckState(entry.visible ? Qt::Checked : Qt::Unchecked);
    }

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    auto* showAll = buttons->addButton(tr("Mostrar todos"), QDialogButtonBox::ResetRole);
    buttons->addButton(HelpDialog::addHelpButton(this, QStringLiteral("toolbar")), QDialogButtonBox::HelpRole);
    connect(showAll, &QPushButton::clicked, this, [this]() {
        for (int i = 0; i < m_list->count(); ++i)
            m_list->item(i)->setCheckState(Qt::Checked);
    });
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(note);
    layout->addWidget(m_list, 1);
    layout->addWidget(buttons);
}

QStringList ToolbarButtonsDialog::hiddenKeys() const {
    QStringList hidden;
    for (int i = 0; i < m_list->count(); ++i) {
        if (m_list->item(i)->checkState() != Qt::Checked)
            hidden << m_list->item(i)->data(Qt::UserRole).toString();
    }
    return hidden;
}

} // namespace rc::ui
