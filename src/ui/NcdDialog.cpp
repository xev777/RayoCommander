// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/NcdDialog.h"

#include <QDialogButtonBox>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QVBoxLayout>

namespace rc::ui {

NcdDialog::NcdDialog(const QStringList& history, QWidget* parent) : QDialog(parent) {
    setWindowTitle(tr("Saltar a directorio (NCD)"));
    setFixedSize(420, 360);

    m_list = new QListWidget(this);
    m_list->addItems(history);

    m_pathEdit = new QLineEdit(this);
    m_pathEdit->setPlaceholderText(tr("Ruta..."));
    if (!history.isEmpty())
        m_pathEdit->setText(history.first());

    connect(m_list, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem* item) {
        m_pathEdit->setText(item->text());
        QDialog::accept();
    });
    connect(m_list, &QListWidget::currentItemChanged, this, [this](QListWidgetItem* item) {
        if (item)
            m_pathEdit->setText(item->text());
    });

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(new QLabel(tr("Directorios recientes:"), this));
    layout->addWidget(m_list, 1);
    layout->addWidget(m_pathEdit);
    layout->addWidget(buttons);
}

void NcdDialog::accept() {
    m_chosenPath = m_pathEdit->text().trimmed();
    if (!m_chosenPath.isEmpty())
        QDialog::accept();
}

} // namespace rc::ui
