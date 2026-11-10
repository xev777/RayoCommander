// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/BookmarksDialog.h"
#include "ui/HelpDialog.h"

#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>

namespace rc::ui {

BookmarksDialog::BookmarksDialog(settings::AppSettings& settings, QString currentDirectory, QWidget* parent)
    : QDialog(parent), m_settings(settings), m_currentDirectory(std::move(currentDirectory)) {
    setWindowTitle(tr("Marcadores"));
    setFixedSize(420, 360);

    m_list = new QListWidget(this);
    connect(m_list, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem*) { jumpToSelected(); });

    auto* addButton = new QPushButton(tr("Agregar carpeta actual"), this);
    auto* removeButton = new QPushButton(tr("Quitar"), this);
    auto* jumpButton = new QPushButton(tr("Ir"), this);
    connect(addButton, &QPushButton::clicked, this, &BookmarksDialog::addCurrent);
    connect(removeButton, &QPushButton::clicked, this, &BookmarksDialog::removeSelected);
    connect(jumpButton, &QPushButton::clicked, this, &BookmarksDialog::jumpToSelected);

    auto* buttonsRow = new QHBoxLayout;
    buttonsRow->addWidget(addButton);
    buttonsRow->addWidget(removeButton);
    buttonsRow->addStretch();
    buttonsRow->addWidget(jumpButton);

    auto* dialogButtons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    dialogButtons->addButton(HelpDialog::addHelpButton(this, QStringLiteral("panels")), QDialogButtonBox::HelpRole);
    connect(dialogButtons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(dialogButtons, &QDialogButtonBox::clicked, this, &QDialog::reject);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(new QLabel(tr("Carpetas favoritas (doble clic para ir):"), this));
    layout->addWidget(m_list, 1);
    layout->addLayout(buttonsRow);
    layout->addWidget(dialogButtons);

    refreshList();
}

void BookmarksDialog::refreshList() {
    m_list->clear();
    m_list->addItems(m_settings.bookmarks());
}

void BookmarksDialog::addCurrent() {
    m_settings.addBookmark(m_currentDirectory);
    refreshList();
}

void BookmarksDialog::removeSelected() {
    QListWidgetItem* item = m_list->currentItem();
    if (!item)
        return;
    m_settings.removeBookmark(item->text());
    refreshList();
}

void BookmarksDialog::jumpToSelected() {
    QListWidgetItem* item = m_list->currentItem();
    if (!item)
        return;
    m_chosenPath = item->text();
    accept();
}

} // namespace rc::ui
