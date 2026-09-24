// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/UserMenuDialog.h"
#include "ui/UserMenuEditorDialog.h"

#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QProcess>
#include <QPushButton>
#include <QVBoxLayout>

namespace rc::ui {

using settings::UserMenuEntry;

UserMenuDialog::UserMenuDialog(settings::AppSettings& settings, QString workingDirectory, QWidget* parent)
    : QDialog(parent), m_settings(settings), m_workingDirectory(std::move(workingDirectory)) {
    setWindowTitle(tr("Menú de usuario (F2)"));
    setFixedSize(420, 360);

    m_list = new QListWidget(this);
    connect(m_list, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem*) { runSelected(); });

    auto* runButton = new QPushButton(tr("Ejecutar"), this);
    auto* editButton = new QPushButton(tr("Editar..."), this);
    auto* closeButton = new QPushButton(tr("Cerrar"), this);
    connect(runButton, &QPushButton::clicked, this, &UserMenuDialog::runSelected);
    connect(editButton, &QPushButton::clicked, this, &UserMenuDialog::openEditor);
    connect(closeButton, &QPushButton::clicked, this, &QDialog::reject);

    auto* buttonsRow = new QHBoxLayout;
    buttonsRow->addWidget(runButton);
    buttonsRow->addWidget(editButton);
    buttonsRow->addStretch();
    buttonsRow->addWidget(closeButton);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(new QLabel(tr("Comandos guardados (doble clic para ejecutar):"), this));
    layout->addWidget(m_list, 1);
    layout->addLayout(buttonsRow);

    refreshList();
}

void UserMenuDialog::refreshList() {
    m_list->clear();
    for (const UserMenuEntry& entry : m_settings.userMenuEntries())
        m_list->addItem(entry.label);
}

void UserMenuDialog::runSelected() {
    const int row = m_list->currentRow();
    const auto entries = m_settings.userMenuEntries();
    if (row < 0 || row >= entries.size())
        return;

    const UserMenuEntry& entry = entries[row];
#ifdef Q_OS_WIN
    const bool started = QProcess::startDetached(
        QStringLiteral("cmd.exe"), { QStringLiteral("/c"), entry.command }, m_workingDirectory);
#else
    const bool started =
        QProcess::startDetached(QStringLiteral("/bin/sh"), { QStringLiteral("-c"), entry.command }, m_workingDirectory);
#endif
    if (!started) {
        QMessageBox::warning(this, tr("Menú de usuario"), tr("No se pudo ejecutar: %1").arg(entry.command));
        return;
    }
    accept();
}

void UserMenuDialog::openEditor() {
    UserMenuEditorDialog editor(m_settings, this);
    if (editor.exec() == QDialog::Accepted)
        refreshList();
}

} // namespace rc::ui
