// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/EmptyFoldersDialog.h"

#include "filesystem/EmptyFolders.h"
#include "filesystem/PathSafety.h"
#include "ui/HelpDialog.h"

#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QThread>
#include <QVBoxLayout>

namespace rc::ui {

EmptyFoldersDialog::EmptyFoldersDialog(const QString& startFolder, QWidget* parent) : QDialog(parent), m_folder(startFolder) {
    setWindowTitle(tr("Buscar carpetas vacías"));
    resize(640, 480);

    m_folderLabel = new QLabel(QDir::toNativeSeparators(m_folder), this);
    m_folderLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    auto* chooseButton = new QPushButton(tr("Elegir carpeta..."), this);
    connect(chooseButton, &QPushButton::clicked, this, &EmptyFoldersDialog::chooseFolder);

    m_searchButton = new QPushButton(tr("Buscar"), this);
    m_searchButton->setDefault(true);
    m_stopButton = new QPushButton(tr("Detener"), this);
    m_stopButton->setEnabled(false);
    connect(m_searchButton, &QPushButton::clicked, this, &EmptyFoldersDialog::startSearch);
    connect(m_stopButton, &QPushButton::clicked, this, [this]() { m_cancel = true; });

    m_status = new QLabel(tr("Elige una carpeta y pulsa Buscar. Se mira también dentro de sus subcarpetas."), this);
    m_status->setWordWrap(true);

    m_list = new QListWidget(this);
    connect(m_list, &QListWidget::itemChanged, this, &EmptyFoldersDialog::updateButtons);

    auto* markAll = new QPushButton(tr("Marcar todas"), this);
    auto* clearAll = new QPushButton(tr("Quitar marcas"), this);
    connect(markAll, &QPushButton::clicked, this, [this]() { setAll(true); });
    connect(clearAll, &QPushButton::clicked, this, [this]() { setAll(false); });
    m_trashButton = new QPushButton(tr("Enviar marcadas a la Papelera"), this);
    m_trashButton->setEnabled(false);
    connect(m_trashButton, &QPushButton::clicked, this, &EmptyFoldersDialog::trashChecked);

    auto* top = new QHBoxLayout;
    top->addWidget(new QLabel(tr("Carpeta:"), this));
    top->addWidget(m_folderLabel, 1);
    top->addWidget(chooseButton);
    auto* run = new QHBoxLayout;
    run->addStretch(1);
    run->addWidget(m_searchButton);
    run->addWidget(m_stopButton);
    auto* actions = new QHBoxLayout;
    actions->addWidget(markAll);
    actions->addWidget(clearAll);
    actions->addStretch(1);
    actions->addWidget(m_trashButton);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    buttons->addButton(HelpDialog::addHelpButton(this, QStringLiteral("emptyfolders")), QDialogButtonBox::HelpRole);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(top);
    layout->addLayout(run);
    layout->addWidget(m_status);
    layout->addWidget(m_list, 1);
    layout->addLayout(actions);
    layout->addWidget(buttons);
}

EmptyFoldersDialog::~EmptyFoldersDialog() {
    m_cancel = true;
    if (m_thread) {
        m_thread->wait();
        delete m_thread;
    }
}

void EmptyFoldersDialog::chooseFolder() {
    const QString chosen = QFileDialog::getExistingDirectory(this, tr("Elegir carpeta"), m_folder);
    if (chosen.isEmpty())
        return;
    m_folder = chosen;
    m_folderLabel->setText(QDir::toNativeSeparators(m_folder));
}

void EmptyFoldersDialog::startSearch() {
    if (m_thread) {
        m_thread->wait();
        delete m_thread;
        m_thread = nullptr;
    }
    m_list->clear();
    m_cancel = false;
    m_searchButton->setEnabled(false);
    m_stopButton->setEnabled(true);
    m_trashButton->setEnabled(false);
    m_status->setText(tr("Buscando carpetas vacías..."));
    const QString folder = m_folder;
    m_thread = QThread::create([this, folder]() {
        const QStringList found = filesystem::findEmptyFolders(folder, m_cancel);
        const bool cancelled = m_cancel.load();
        QMetaObject::invokeMethod(
            this,
            [this, found, cancelled]() {
                showResults(found);
                if (cancelled)
                    m_status->setText(tr("Búsqueda detenida."));
            },
            Qt::QueuedConnection);
    });
    m_thread->start();
}

void EmptyFoldersDialog::showResults(const QStringList& folders) {
    m_list->blockSignals(true);
    for (const QString& folder : folders) {
        auto* item = new QListWidgetItem(QDir::toNativeSeparators(folder), m_list);
        item->setData(Qt::UserRole, folder);
        item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable);
        item->setCheckState(Qt::Checked);
    }
    m_list->blockSignals(false);
    m_searchButton->setEnabled(true);
    m_stopButton->setEnabled(false);
    m_status->setText(folders.isEmpty() ? tr("No hay carpetas vacías.")
                                        : tr("%1 carpetas vacías. Desmarca las que quieras conservar.").arg(folders.size()));
    updateButtons();
}

void EmptyFoldersDialog::setAll(bool checked) {
    m_list->blockSignals(true);
    for (int i = 0; i < m_list->count(); ++i)
        m_list->item(i)->setCheckState(checked ? Qt::Checked : Qt::Unchecked);
    m_list->blockSignals(false);
    updateButtons();
}

void EmptyFoldersDialog::updateButtons() {
    int checked = 0;
    for (int i = 0; i < m_list->count(); ++i)
        checked += m_list->item(i)->checkState() == Qt::Checked;
    m_trashButton->setEnabled(checked > 0 && !m_stopButton->isEnabled());
    m_trashButton->setText(checked > 0 ? tr("Enviar %1 a la Papelera").arg(checked) : tr("Enviar marcadas a la Papelera"));
}

void EmptyFoldersDialog::trashChecked() {
    int checked = 0;
    for (int i = 0; i < m_list->count(); ++i)
        checked += m_list->item(i)->checkState() == Qt::Checked;
    if (checked == 0)
        return;
    // Empty folders are normal inside system/program folders (some programs need them): sharper question there.
    bool inSystemArea = false;
    for (int i = 0; i < m_list->count(); ++i) {
        if (m_list->item(i)->checkState() == Qt::Checked)
            inSystemArea = inSystemArea || filesystem::isInsideSystemArea(m_list->item(i)->data(Qt::UserRole).toString());
    }
    QString question = tr("¿Enviar %1 carpeta(s) vacía(s) a la Papelera? Se pueden recuperar desde la Papelera.").arg(checked);
    if (inSystemArea)
        question += tr("\n\n⚠ Esto está dentro de una carpeta del sistema o de programas instalados: borrarlo puede romper Windows o alguna aplicación.");
    if (QMessageBox::question(this, windowTitle(), question, QMessageBox::Yes | QMessageBox::No,
                              inSystemArea ? QMessageBox::No : QMessageBox::Yes) != QMessageBox::Yes)
        return;
    int failed = 0;
    for (int i = m_list->count() - 1; i >= 0; --i) {
        QListWidgetItem* item = m_list->item(i);
        if (item->checkState() != Qt::Checked)
            continue;
        const QString path = item->data(Qt::UserRole).toString();
        // Re-check right before deleting: something may have been saved into the folder since the search.
        if (!filesystem::protectedPathReason(path).isEmpty() || !filesystem::holdsNoFiles(path)) {
            ++failed;
            continue;
        }
        if (QFile::moveToTrash(path))
            delete m_list->takeItem(i);
        else
            ++failed;
    }
    m_status->setText(failed == 0 ? tr("Listo: carpetas enviadas a la Papelera.")
                                  : tr("%1 carpeta(s) no se enviaron (ya no están vacías o no hay permiso).").arg(failed));
    updateButtons();
}

} // namespace rc::ui
