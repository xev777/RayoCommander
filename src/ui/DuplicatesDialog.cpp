// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/DuplicatesDialog.h"
#include "filesystem/PathSafety.h"

#include "ui/HelpDialog.h"

#include <QComboBox>
#include <QDateTime>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QThread>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace rc::ui {

namespace {

constexpr int kPathRole = Qt::UserRole;
constexpr int kSizeRole = Qt::UserRole + 1;

QString sizeText(qint64 bytes) {
    return QLocale().formattedDataSize(bytes);
}

} // namespace

DuplicatesDialog::DuplicatesDialog(const QString& startFolder, QWidget* parent) : QDialog(parent), m_folder(startFolder) {
    setWindowTitle(tr("Buscar duplicados"));
    resize(760, 560);

    m_folderLabel = new QLabel(this);
    m_folderLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    auto* chooseButton = new QPushButton(tr("Elegir carpeta..."), this);
    connect(chooseButton, &QPushButton::clicked, this, &DuplicatesDialog::chooseFolder);

    m_minSize = new QComboBox(this);
    m_minSize->addItem(tr("Cualquier tamaño"), 1);
    m_minSize->addItem(tr("Desde 100 KB"), 100 * 1024);
    m_minSize->addItem(tr("Desde 1 MB"), 1024 * 1024);
    m_minSize->addItem(tr("Desde 100 MB"), 100 * 1024 * 1024);
    m_minSize->setToolTip(tr("Ignora los archivos más pequeños que esto (los archivos vacíos nunca cuentan)."));

    m_searchButton = new QPushButton(tr("Buscar"), this);
    m_searchButton->setDefault(true);
    m_stopButton = new QPushButton(tr("Detener"), this);
    m_stopButton->setEnabled(false);
    connect(m_searchButton, &QPushButton::clicked, this, &DuplicatesDialog::startSearch);
    connect(m_stopButton, &QPushButton::clicked, this, [this]() { m_cancel = true; });

    auto* top = new QHBoxLayout;
    top->addWidget(new QLabel(tr("Carpeta:"), this));
    top->addWidget(m_folderLabel, 1);
    top->addWidget(chooseButton);
    auto* options = new QHBoxLayout;
    options->addWidget(m_minSize);
    options->addStretch(1);
    options->addWidget(m_searchButton);
    options->addWidget(m_stopButton);

    m_status = new QLabel(tr("Elige una carpeta y pulsa Buscar. Se mira también dentro de sus subcarpetas."), this);
    m_status->setWordWrap(true);

    m_tree = new QTreeWidget(this);
    m_tree->setColumnCount(4);
    m_tree->setHeaderLabels({tr("Archivo"), tr("Carpeta"), tr("Tamaño"), tr("Modificado")});
    m_tree->setRootIsDecorated(true);
    m_tree->setUniformRowHeights(true);
    m_tree->header()->setStretchLastSection(false);
    m_tree->header()->setSectionResizeMode(0, QHeaderView::Interactive);
    m_tree->header()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_tree->setColumnWidth(0, 240);
    connect(m_tree, &QTreeWidget::itemChanged, this, [this]() { updateSummary(); });
    connect(m_tree, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem* item) {
        m_goButton->setEnabled(item && item->parent());
    });

    m_markButton = new QPushButton(tr("Marcar todas menos la más antigua"), this);
    m_markButton->setToolTip(tr("En cada grupo deja sin marcar la copia más antigua (suele ser el original)."));
    m_clearButton = new QPushButton(tr("Quitar marcas"), this);
    m_goButton = new QPushButton(tr("Ir a la carpeta"), this);
    m_goButton->setEnabled(false);
    m_trashButton = new QPushButton(tr("Enviar marcados a la Papelera"), this);
    m_trashButton->setEnabled(false);
    connect(m_markButton, &QPushButton::clicked, this, &DuplicatesDialog::markAllButOldest);
    connect(m_clearButton, &QPushButton::clicked, this, &DuplicatesDialog::clearMarks);
    connect(m_trashButton, &QPushButton::clicked, this, &DuplicatesDialog::trashMarked);
    connect(m_goButton, &QPushButton::clicked, this, [this]() {
        if (QTreeWidgetItem* item = m_tree->currentItem(); item && item->parent())
            emit goToFolder(QFileInfo(item->data(0, kPathRole).toString()).absolutePath());
    });

    auto* actions = new QHBoxLayout;
    actions->addWidget(m_markButton);
    actions->addWidget(m_clearButton);
    actions->addWidget(m_goButton);
    actions->addStretch(1);
    actions->addWidget(m_trashButton);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    buttons->addButton(HelpDialog::addHelpButton(this, QStringLiteral("duplicates")), QDialogButtonBox::HelpRole);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(top);
    layout->addLayout(options);
    layout->addWidget(m_status);
    layout->addWidget(m_tree, 1);
    layout->addLayout(actions);
    layout->addWidget(buttons);

    m_folderLabel->setText(QDir::toNativeSeparators(m_folder));
    setSearching(false);
}

DuplicatesDialog::~DuplicatesDialog() {
    m_cancel = true;
    if (m_thread) {
        m_thread->wait();
        delete m_thread;
    }
}

void DuplicatesDialog::chooseFolder() {
    const QString chosen = QFileDialog::getExistingDirectory(this, tr("Elegir carpeta"), m_folder);
    if (chosen.isEmpty())
        return;
    m_folder = chosen;
    m_folderLabel->setText(QDir::toNativeSeparators(m_folder));
}

void DuplicatesDialog::setSearching(bool searching) {
    m_searchButton->setEnabled(!searching);
    m_stopButton->setEnabled(searching);
    m_minSize->setEnabled(!searching);
    m_markButton->setEnabled(!searching && m_tree->topLevelItemCount() > 0);
    m_clearButton->setEnabled(!searching && m_tree->topLevelItemCount() > 0);
}

void DuplicatesDialog::startSearch() {
    if (m_thread) {
        m_thread->wait();
        delete m_thread;
        m_thread = nullptr;
    }
    m_tree->clear();
    m_cancel = false;
    setSearching(true);
    m_trashButton->setEnabled(false);
    m_status->setText(tr("Buscando archivos..."));

    const QString folder = m_folder;
    const qint64 minSize = m_minSize->currentData().toLongLong();
    m_thread = QThread::create([this, folder, minSize]() {
        const auto groups = filesystem::findDuplicates(
            folder, minSize, m_cancel, [this](const QString& phase, qint64 done, qint64 total) {
                QMetaObject::invokeMethod(
                    this,
                    [this, phase, done, total]() {
                        m_status->setText(phase == QLatin1String("listing")
                                              ? tr("Buscando archivos... %1 encontrados").arg(done)
                                              : tr("Comparando contenido... %1 de %2").arg(done).arg(total));
                    },
                    Qt::QueuedConnection);
            });
        const bool cancelled = m_cancel.load();
        QMetaObject::invokeMethod(
            this,
            [this, groups, cancelled]() {
                showResults(groups);
                if (cancelled)
                    m_status->setText(tr("Búsqueda detenida. %1").arg(m_status->text()));
            },
            Qt::QueuedConnection);
    });
    m_thread->start();
}

void DuplicatesDialog::showResults(const QVector<filesystem::DuplicateGroup>& groups) {
    m_tree->setUpdatesEnabled(false);
    m_tree->blockSignals(true);
    qint64 wasted = 0;
    for (const filesystem::DuplicateGroup& group : groups) {
        auto* top = new QTreeWidgetItem(m_tree);
        top->setText(0, tr("%1 copias iguales de %2").arg(group.paths.size()).arg(sizeText(group.size)));
        top->setText(2, tr("sobran %1").arg(sizeText(group.wastedBytes())));
        top->setFirstColumnSpanned(false);
        top->setFlags(Qt::ItemIsEnabled);
        QFont bold = top->font(0);
        bold.setBold(true);
        top->setFont(0, bold);
        wasted += group.wastedBytes();
        for (const QString& path : group.paths) {
            const QFileInfo info(path);
            auto* child = new QTreeWidgetItem(top);
            child->setText(0, info.fileName());
            child->setText(1, QDir::toNativeSeparators(info.absolutePath()));
            child->setText(2, sizeText(group.size));
            child->setText(3, QLocale().toString(info.lastModified(), QLocale::ShortFormat));
            child->setData(0, kPathRole, path);
            child->setData(0, kSizeRole, group.size);
            child->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable);
            child->setCheckState(0, Qt::Unchecked);
        }
        top->setExpanded(true);
    }
    m_tree->blockSignals(false);
    m_tree->setUpdatesEnabled(true);
    m_status->setText(groups.isEmpty() ? tr("No se encontraron archivos duplicados.")
                                       : tr("%1 grupos de duplicados; se podrían liberar %2. Marca las copias que sobran.")
                                             .arg(groups.size())
                                             .arg(sizeText(wasted)));
    setSearching(false);
    updateSummary();
}

void DuplicatesDialog::markAllButOldest() {
    m_tree->blockSignals(true);
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i) {
        QTreeWidgetItem* group = m_tree->topLevelItem(i);
        for (int c = 0; c < group->childCount(); ++c)
            group->child(c)->setCheckState(0, c == 0 ? Qt::Unchecked : Qt::Checked); // children are oldest-first
    }
    m_tree->blockSignals(false);
    updateSummary();
}

void DuplicatesDialog::clearMarks() {
    m_tree->blockSignals(true);
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i)
        for (int c = 0; c < m_tree->topLevelItem(i)->childCount(); ++c)
            m_tree->topLevelItem(i)->child(c)->setCheckState(0, Qt::Unchecked);
    m_tree->blockSignals(false);
    updateSummary();
}

void DuplicatesDialog::updateSummary() {
    int marked = 0;
    qint64 bytes = 0;
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i) {
        const QTreeWidgetItem* group = m_tree->topLevelItem(i);
        for (int c = 0; c < group->childCount(); ++c) {
            if (group->child(c)->checkState(0) == Qt::Checked) {
                ++marked;
                bytes += group->child(c)->data(0, kSizeRole).toLongLong();
            }
        }
    }
    m_trashButton->setEnabled(marked > 0 && !m_stopButton->isEnabled());
    m_trashButton->setText(marked > 0 ? tr("Enviar %1 marcados a la Papelera (%2)").arg(marked).arg(sizeText(bytes))
                                      : tr("Enviar marcados a la Papelera"));
}

void DuplicatesDialog::trashMarked() {
    QVector<QTreeWidgetItem*> marked;
    qint64 bytes = 0;
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i) {
        QTreeWidgetItem* group = m_tree->topLevelItem(i);
        int checked = 0;
        for (int c = 0; c < group->childCount(); ++c) {
            if (group->child(c)->checkState(0) == Qt::Checked) {
                ++checked;
                marked.append(group->child(c));
                bytes += group->child(c)->data(0, kSizeRole).toLongLong();
            }
        }
        // Never remove every copy: that would delete the file for good, not just the duplicates.
        if (checked == group->childCount() && checked > 0) {
            QMessageBox::warning(this, windowTitle(),
                                 tr("En el grupo «%1» están marcadas todas las copias. Deja al menos una sin marcar.")
                                     .arg(group->child(0)->text(0)));
            return;
        }
    }
    if (marked.isEmpty())
        return;
    // Duplicate DLLs and the like abound inside system and program folders: removing them can break Windows or
    // an application, so there the question is sharper and defaults to "No".
    bool inSystemArea = false;
    for (QTreeWidgetItem* item : marked)
        inSystemArea = inSystemArea || filesystem::isInsideSystemArea(item->data(0, kPathRole).toString());
    QString question = tr("¿Enviar %1 archivo(s) duplicado(s) a la Papelera? Se liberan %2 y se pueden recuperar de la Papelera.")
                           .arg(marked.size())
                           .arg(sizeText(bytes));
    if (inSystemArea)
        question += tr("\n\n⚠ Esto está dentro de una carpeta del sistema o de programas instalados: borrarlo puede romper Windows o alguna aplicación.");
    if (QMessageBox::question(this, windowTitle(), question, QMessageBox::Yes | QMessageBox::No,
                              inSystemArea ? QMessageBox::No : QMessageBox::Yes) != QMessageBox::Yes)
        return;

    int failed = 0;
    for (QTreeWidgetItem* item : marked) {
        if (QFile::moveToTrash(item->data(0, kPathRole).toString())) {
            QTreeWidgetItem* group = item->parent();
            delete item;
            if (group && group->childCount() < 2) // a lone file is no longer a duplicate
                delete group;
        } else {
            ++failed;
        }
    }
    updateSummary();
    m_status->setText(failed == 0 ? tr("Listo: %1 archivo(s) enviados a la Papelera.").arg(marked.size())
                                  : tr("%1 enviados a la Papelera; %2 no se pudieron (en uso o sin permiso).")
                                        .arg(marked.size() - failed)
                                        .arg(failed));
}

} // namespace rc::ui
