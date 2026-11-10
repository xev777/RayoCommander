// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/DiskUsageDialog.h"
#include "ui/HelpDialog.h"
#include "filesystem/PathUtils.h"
#include "ui/PropertiesDialog.h"
#include "ui/TreemapWidget.h"

#include <QDialogButtonBox>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QHBoxLayout>
#include <QHash>
#include <QHeaderView>
#include <QIcon>
#include <QLabel>
#include <QListWidget>
#include <QLocale>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPixmap>
#include <QProgressBar>
#include <QPushButton>
#include <QSplitter>
#include <QStorageInfo>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <functional>

namespace rc::ui {

namespace {
/// Where "go to this item" should land: the item itself, or -- for the stand-in node that stands for a
/// folder's many small files -- the folder that holds them.
QString locationPath(const filesystem::DiskUsageNode& node) {
    return node.isAggregate && node.parent ? node.parent->path() : node.path();
}
} // namespace


using filesystem::DiskUsageNode;

namespace {
constexpr int kNodeRole = Qt::UserRole;
constexpr int kPopulatedRole = Qt::UserRole + 1;
constexpr int kMaxChildrenShown = 500;

QString formatPercent(qint64 part, qint64 whole) {
    if (whole <= 0)
        return QStringLiteral("-");
    return QStringLiteral("%1%").arg(QString::number(100.0 * static_cast<double>(part) / static_cast<double>(whole), 'f', 1));
}
} // namespace

DiskUsageDialog::DiskUsageDialog(QString startDirectory, QWidget* parent)
    : QDialog(parent), m_startDirectory(std::move(startDirectory)) {
    setWindowTitle(tr("Espacio en disco"));
    resize(940, 680);

    m_pathLabel = new QLabel(this);
    m_pathLabel->setStyleSheet(QStringLiteral("font-weight: bold;"));
    m_freeSpaceLabel = new QLabel(this);
    m_freeSpaceLabel->setToolTip(tr("Espacio libre en la unidad de la carpeta analizada"));
    m_chooseButton = new QPushButton(tr("Elegir carpeta..."), this);
    m_rescanButton = new QPushButton(tr("Volver a analizar"), this);
    m_cancelScanButton = new QPushButton(tr("Cancelar análisis"), this);
    m_cancelScanButton->setEnabled(false);
    connect(m_chooseButton, &QPushButton::clicked, this, &DiskUsageDialog::chooseFolder);
    connect(m_rescanButton, &QPushButton::clicked, this, &DiskUsageDialog::rescan);
    connect(m_cancelScanButton, &QPushButton::clicked, this, &DiskUsageDialog::cancelScan);

    auto* topRow = new QHBoxLayout;
    topRow->addWidget(m_pathLabel, 1);
    topRow->addWidget(m_freeSpaceLabel);
    topRow->addWidget(m_chooseButton);
    topRow->addWidget(m_rescanButton);
    topRow->addWidget(m_cancelScanButton);

    m_statusLabel = new QLabel(this);
    m_progressBar = new QProgressBar(this);
    m_progressBar->setTextVisible(false);
    m_progressBar->setMaximumHeight(10);

    m_tree = new QTreeWidget(this);
    m_tree->setColumnCount(4);
    m_tree->setHeaderLabels({ tr("Nombre"), tr("Tamaño"), tr("%"), tr("Elementos") });
    m_tree->setUniformRowHeights(true);
    m_tree->setSortingEnabled(false);
    m_tree->header()->resizeSection(0, 260);
    connect(m_tree, &QTreeWidget::itemExpanded, this, &DiskUsageDialog::onItemExpanded);
    connect(m_tree, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem*, QTreeWidgetItem*) { onTreeSelectionChanged(); });
    connect(m_tree, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem* item, int) {
        const auto node = item ? qvariant_cast<std::shared_ptr<DiskUsageNode>>(item->data(0, kNodeRole)) : nullptr;
        if (!node)
            return;
        if (node->isDir) {
            if (!node->children.isEmpty())
                m_treemap->drillInto(node);
        } else if (node->isAggregate) {
            navigateToDirectory(locationPath(*node));
        } else {
            navigateToFile(node->path());
        }
    });
    m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_tree, &QTreeWidget::customContextMenuRequested, this, [this](const QPoint& pos) {
        // Right-clicking a row selects it first, same as the panels do -- so the menu's
        // actions act on the row actually clicked, not wherever the cursor happened to be.
        if (QTreeWidgetItem* item = m_tree->itemAt(pos))
            m_tree->setCurrentItem(item);
        const auto node = selectedTreeNode();
        if (!node)
            return;
        QMenu menu(this);
        if (node->isDir)
            menu.addAction(tr("Ir a esta carpeta"), this, [this, node]() { navigateToDirectory(node->path()); });
        else if (node->isAggregate)
            menu.addAction(tr("Ir a la carpeta"), this, [this, node]() { navigateToDirectory(locationPath(*node)); });
        else
            menu.addAction(tr("Abrir ubicación"), this, [this, node]() { navigateToFile(node->path()); });
        menu.addSeparator();
        menu.addAction(tr("Propiedades..."), this, [this, node]() {
            PropertiesDialog dialog(locationPath(*node), this);
            dialog.exec();
        });
        if (node != m_root && !node->isAggregate)
            if (!node->isAggregate)
        menu.addAction(tr("Eliminar..."), this, [this, node]() { deleteNode(node); });
        menu.exec(m_tree->viewport()->mapToGlobal(pos));
    });

    m_legend = new QListWidget(this);
    m_legend->setMaximumWidth(260);

    auto* splitter = new QSplitter(Qt::Horizontal, this);
    splitter->addWidget(m_tree);
    splitter->addWidget(m_legend);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 0);

    m_upButton = new QPushButton(tr("↑ Subir"), this);
    m_upButton->setEnabled(false);
    connect(m_upButton, &QPushButton::clicked, this, [this]() { m_treemap->goBack(); });
    m_breadcrumbLabel = new QLabel(this);

    auto* breadcrumbRow = new QHBoxLayout;
    breadcrumbRow->addWidget(m_upButton);
    breadcrumbRow->addWidget(m_breadcrumbLabel, 1);

    m_treemap = new TreemapWidget(this);
    connect(m_treemap, &TreemapWidget::viewChanged, this, &DiskUsageDialog::onTreemapViewChanged);
    connect(m_treemap, &TreemapWidget::directoryActivated, this, &DiskUsageDialog::navigateToDirectory);
    connect(m_treemap, &TreemapWidget::fileActivated, this, &DiskUsageDialog::navigateToFile);
    connect(m_treemap, &TreemapWidget::nodeSelected, this, &DiskUsageDialog::onTreemapNodeSelected);
    connect(m_treemap, &TreemapWidget::contextMenuRequestedFor, this, &DiskUsageDialog::showTreemapContextMenu);

    auto* breadcrumbWidget = new QWidget(this);
    breadcrumbWidget->setLayout(breadcrumbRow);

    m_goHereButton = new QPushButton(tr("Ir a esta carpeta"), this);
    m_openLocationButton = new QPushButton(tr("Abrir ubicación"), this);
    m_propertiesButton = new QPushButton(tr("Propiedades..."), this);
    m_deleteButton = new QPushButton(tr("Eliminar..."), this);
    connect(m_goHereButton, &QPushButton::clicked, this, &DiskUsageDialog::goHere);
    connect(m_openLocationButton, &QPushButton::clicked, this, &DiskUsageDialog::openLocationForSelection);
    connect(m_propertiesButton, &QPushButton::clicked, this, &DiskUsageDialog::showPropertiesForSelection);
    connect(m_deleteButton, &QPushButton::clicked, this, &DiskUsageDialog::deleteSelection);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    buttons->addButton(HelpDialog::addHelpButton(this, QStringLiteral("diskusage")), QDialogButtonBox::HelpRole);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* bottomRow = new QHBoxLayout;
    bottomRow->addWidget(m_goHereButton);
    bottomRow->addWidget(m_openLocationButton);
    bottomRow->addWidget(m_propertiesButton);
    bottomRow->addWidget(m_deleteButton);
    bottomRow->addStretch(1);
    bottomRow->addWidget(buttons);

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(topRow);
    layout->addWidget(m_statusLabel);
    layout->addWidget(m_progressBar);
    layout->addWidget(splitter, 2);
    layout->addWidget(breadcrumbWidget);
    layout->addWidget(m_treemap, 3);
    layout->addLayout(bottomRow);

    updateButtonStates();
    startScan(m_startDirectory);
}

DiskUsageDialog::~DiskUsageDialog() = default;

void DiskUsageDialog::startScan(const QString& path) {
    m_scanner.reset(); // destructor cancels + waits for any previous scan first
    m_root.reset();
    m_tree->clear();
    m_legend->clear();
    m_treemap->setRoot(nullptr);

    m_pathLabel->setText(path);
    const QStorageInfo storage(path);
    m_freeSpaceLabel->setText(storage.isValid() && storage.isReady()
                                   ? tr("Libre: %1 de %2")
                                         .arg(QLocale().formattedDataSize(storage.bytesAvailable()),
                                              QLocale().formattedDataSize(storage.bytesTotal()))
                                   : QString());
    m_statusLabel->setText(tr("Analizando..."));
    m_progressBar->setRange(0, 0); // indeterminate: total size isn't known ahead of time
    m_progressBar->setVisible(true);
    m_cancelScanButton->setEnabled(true);
    m_rescanButton->setEnabled(false);
    m_chooseButton->setEnabled(false);
    updateButtonStates();

    m_scanner = std::make_unique<filesystem::DiskUsageScanner>(path, this);
    connect(m_scanner.get(), &filesystem::DiskUsageScanner::progress, this, &DiskUsageDialog::onScanProgress);
    connect(m_scanner.get(), &filesystem::DiskUsageScanner::partialTree, this, &DiskUsageDialog::onScanPartialTree);
    connect(m_scanner.get(), &filesystem::DiskUsageScanner::finished, this, &DiskUsageDialog::onScanFinished);
    m_scanner->start();
}

void DiskUsageDialog::onScanProgress(qint64 bytesScanned, qint64 filesScanned, const QString& currentPath) {
    const QString elided = m_statusLabel->fontMetrics().elidedText(currentPath, Qt::ElideMiddle, 500);
    m_statusLabel->setText(
        tr("%1 archivo(s), %2 analizados -- %3")
            .arg(filesScanned)
            .arg(QLocale().formattedDataSize(bytesScanned), elided));
}

void DiskUsageDialog::onScanPartialTree(std::shared_ptr<DiskUsageNode> partialRoot) {
    // Only the treemap (the actual "live map") and the small legend get updated from
    // these in-progress snapshots. The QTreeWidget is left for onScanFinished(): rebuilding
    // it from scratch every ~500ms would lose whatever the user has expanded/selected far
    // more disruptively than the treemap's own updateRoot() (which preserves drill-down).
    m_root = std::move(partialRoot);
    m_treemap->updateRoot(m_root);
    populateLegend();
    updateButtonStates();
}

void DiskUsageDialog::onScanFinished(std::shared_ptr<DiskUsageNode> root, bool wasCancelled) {
    m_root = std::move(root);

    m_progressBar->setRange(0, 1);
    m_progressBar->setValue(1);
    m_progressBar->setVisible(false);
    m_cancelScanButton->setEnabled(false);
    m_rescanButton->setEnabled(true);
    m_chooseButton->setEnabled(true);

    if (!m_root) {
        m_statusLabel->setText(tr("No se pudo analizar \"%1\".").arg(m_pathLabel->text()));
        updateButtonStates();
        return;
    }

    m_statusLabel->setText(wasCancelled
                                ? tr("Análisis cancelado -- %1, %2 archivo(s) antes de cancelar.")
                                      .arg(QLocale().formattedDataSize(m_root->sizeBytes))
                                      .arg(m_root->fileCount)
                                : tr("Completado: %1, %2 archivo(s).")
                                      .arg(QLocale().formattedDataSize(m_root->sizeBytes))
                                      .arg(m_root->fileCount));

    populateRootItem();
    m_treemap->setRoot(m_root);
    populateLegend();
    updateButtonStates();
}

void DiskUsageDialog::chooseFolder() {
    const QString chosen = QFileDialog::getExistingDirectory(this, tr("Elegir carpeta a analizar"), m_pathLabel->text());
    if (!chosen.isEmpty())
        startScan(chosen);
}

void DiskUsageDialog::rescan() {
    startScan(m_pathLabel->text());
}

void DiskUsageDialog::cancelScan() {
    if (m_scanner)
        m_scanner->cancel();
}

void DiskUsageDialog::goHere() {
    if (const auto view = m_treemap->currentView())
        navigateToDirectory(view->path());
}

void DiskUsageDialog::openLocationForSelection() {
    const auto node = selectedTreeNode();
    if (node && node->isAggregate)
        navigateToDirectory(locationPath(*node));
    else if (node && !node->isDir)
        navigateToFile(node->path());
}

void DiskUsageDialog::deleteSelection() {
    deleteNode(selectedTreeNode());
}

void DiskUsageDialog::deleteNode(const std::shared_ptr<DiskUsageNode>& node) {
    if (!node || node == m_root)
        return;
    if (node->isAggregate) {
        QMessageBox::information(this, tr("Eliminar"),
                                  tr("Este elemento agrupa los archivos pequeños de una carpeta; abre la carpeta para borrar archivos concretos."));
        return;
    }

    if (filesystem::isSystemProtected(node->path())) {
        QMessageBox::warning(this, tr("Eliminar"),
                              tr("\"%1\" es un archivo protegido del sistema y no se puede eliminar desde aquí.")
                                  .arg(node->name));
        return;
    }

    const auto answer =
        QMessageBox::question(this, tr("Eliminar"),
                               tr("¿Enviar \"%1\" a la papelera?\n\n%2 -- %3 archivo(s).")
                                   .arg(node->name, QLocale().formattedDataSize(node->sizeBytes))
                                   .arg(node->fileCount),
                               QMessageBox::Yes | QMessageBox::No);
    if (answer != QMessageBox::Yes)
        return;

    if (!QFile::moveToTrash(node->path())) {
        QMessageBox::warning(this, tr("Eliminar"), tr("No se pudo enviar \"%1\" a la papelera.").arg(node->name));
        return;
    }

    if (DiskUsageNode* parent = node->parent) {
        for (DiskUsageNode* ancestor = parent; ancestor; ancestor = ancestor->parent) {
            ancestor->sizeBytes -= node->sizeBytes;
            ancestor->fileCount -= node->fileCount;
        }
        auto& siblings = parent->children;
        siblings.erase(std::remove_if(siblings.begin(), siblings.end(),
                                       [&](const std::shared_ptr<DiskUsageNode>& n) { return n.get() == node.get(); }),
                        siblings.end());
    }

    // Rebuilding the tree (instead of surgically patching every ancestor row/item) loses
    // the current expansion state but keeps the data and the display trivially
    // consistent; the treemap's own drilled-down view is untouched since it holds its own
    // shared_ptr chain, independent of the tree widget.
    populateRootItem();
    populateLegend();
    m_treemap->update();
    updateButtonStates();
}

void DiskUsageDialog::showPropertiesForSelection() {
    const auto node = selectedTreeNode();
    if (!node)
        return;
    PropertiesDialog dialog(locationPath(*node), this);
    dialog.exec();
}

void DiskUsageDialog::navigateToFile(const QString& absolutePath) {
    const QFileInfo info(absolutePath);
    m_chosenDirectory = info.absolutePath();
    m_chosenFileName = info.fileName();
    accept();
}

void DiskUsageDialog::navigateToDirectory(const QString& absolutePath) {
    m_chosenDirectory = absolutePath;
    m_chosenFileName.clear();
    accept();
}

namespace {
QTreeWidgetItem* makeTreeItem(const std::shared_ptr<DiskUsageNode>& node, qint64 totalForPercent) {
    auto* item = new QTreeWidgetItem();
    item->setText(0, node->name.isEmpty() ? node->path() : node->name);
    item->setText(1, QLocale().formattedDataSize(node->sizeBytes));
    item->setText(2, formatPercent(node->sizeBytes, totalForPercent));
    item->setText(3, QString::number(node->fileCount));
    item->setTextAlignment(1, Qt::AlignRight | Qt::AlignVCenter);
    item->setTextAlignment(2, Qt::AlignRight | Qt::AlignVCenter);
    item->setTextAlignment(3, Qt::AlignRight | Qt::AlignVCenter);
    item->setData(0, kNodeRole, QVariant::fromValue(node));

    if (node->isDir && !node->children.isEmpty()) {
        new QTreeWidgetItem(item, QStringList{ QStringLiteral("...") }); // expand-arrow placeholder
        item->setData(0, kPopulatedRole, false);
    } else {
        item->setData(0, kPopulatedRole, true);
    }
    return item;
}
} // namespace

void DiskUsageDialog::populateRootItem() {
    m_tree->clear();
    if (!m_root)
        return;
    QTreeWidgetItem* rootItem = makeTreeItem(m_root, m_root->sizeBytes);
    m_tree->addTopLevelItem(rootItem);
    populateChildren(rootItem, m_root);
    rootItem->setExpanded(true);
}

void DiskUsageDialog::populateChildren(QTreeWidgetItem* item, const std::shared_ptr<DiskUsageNode>& node) {
    while (item->childCount() > 0)
        delete item->takeChild(0);

    const qint64 total = m_root ? m_root->sizeBytes : node->sizeBytes;
    int shown = 0;
    int remainderCount = 0;
    qint64 remainderBytes = 0;
    for (const auto& child : node->children) {
        if (shown < kMaxChildrenShown) {
            item->addChild(makeTreeItem(child, total));
            ++shown;
        } else {
            ++remainderCount;
            remainderBytes += child->sizeBytes;
        }
    }
    if (remainderCount > 0) {
        auto* more = new QTreeWidgetItem(
            item, QStringList{ tr("(%1 elemento(s) más, %2)").arg(remainderCount).arg(QLocale().formattedDataSize(remainderBytes)) });
        more->setFlags(more->flags() & ~Qt::ItemIsSelectable);
        QFont font = more->font(0);
        font.setItalic(true);
        more->setFont(0, font);
    }
    item->setData(0, kPopulatedRole, true);
}

void DiskUsageDialog::onItemExpanded(QTreeWidgetItem* item) {
    if (!item || item->data(0, kPopulatedRole).toBool())
        return;
    const auto node = qvariant_cast<std::shared_ptr<DiskUsageNode>>(item->data(0, kNodeRole));
    if (node)
        populateChildren(item, node);
}

void DiskUsageDialog::onTreeSelectionChanged() {
    updateButtonStates();
    if (m_syncingSelection)
        return;
    const auto node = selectedTreeNode();
    if (!node)
        return;
    m_syncingSelection = true;
    m_treemap->setSelected(node);
    m_syncingSelection = false;
}

void DiskUsageDialog::onTreemapNodeSelected(std::shared_ptr<DiskUsageNode> node) {
    if (m_syncingSelection || !node)
        return;
    m_syncingSelection = true;
    selectNodeInTree(node);
    m_syncingSelection = false;
}

void DiskUsageDialog::selectNodeInTree(const std::shared_ptr<DiskUsageNode>& node) {
    if (!node || m_tree->topLevelItemCount() == 0)
        return;

    // Ancestor chain from the root down to (and including) `node`.
    QVector<DiskUsageNode*> chain;
    for (DiskUsageNode* n = node.get(); n; n = n->parent)
        chain.prepend(n);

    QTreeWidgetItem* item = m_tree->topLevelItem(0);
    const auto rootNode = qvariant_cast<std::shared_ptr<DiskUsageNode>>(item->data(0, kNodeRole));
    if (chain.isEmpty() || !rootNode || rootNode.get() != chain.first())
        return; // stale node from a previous scan -- nothing sane to select
    for (int i = 1; i < chain.size(); ++i) {
        if (!item->data(0, kPopulatedRole).toBool()) {
            const auto itemNode = qvariant_cast<std::shared_ptr<DiskUsageNode>>(item->data(0, kNodeRole));
            if (itemNode)
                populateChildren(item, itemNode);
        }
        QTreeWidgetItem* next = nullptr;
        for (int c = 0; c < item->childCount(); ++c) {
            QTreeWidgetItem* child = item->child(c);
            const auto childNode = qvariant_cast<std::shared_ptr<DiskUsageNode>>(child->data(0, kNodeRole));
            if (childNode && childNode.get() == chain[i]) {
                next = child;
                break;
            }
        }
        if (!next)
            return; // e.g. past the kMaxChildrenShown cutoff -- nothing to select
        item->setExpanded(true);
        item = next;
    }
    m_tree->setCurrentItem(item);
    m_tree->scrollToItem(item);
}

void DiskUsageDialog::onTreemapViewChanged(std::shared_ptr<DiskUsageNode> node) {
    QStringList parts;
    for (DiskUsageNode* n = node.get(); n; n = n->parent)
        parts.prepend(n->name.isEmpty() ? n->path() : n->name);
    m_breadcrumbLabel->setText(parts.join(QStringLiteral(" › ")));
    m_upButton->setEnabled(m_treemap->canGoBack());
    updateButtonStates();
}

void DiskUsageDialog::showTreemapContextMenu(std::shared_ptr<DiskUsageNode> node, const QPoint& globalPos) {
    if (!node)
        return;
    QMenu menu(this);
    if (node->isDir && !node->children.isEmpty())
        menu.addAction(tr("Entrar"), this, [this, node]() { m_treemap->drillInto(node); });
    menu.addAction(tr("Ir a esta ubicación"), this, [this, node]() {
        if (node->isDir || node->isAggregate)
            navigateToDirectory(locationPath(*node));
        else
            navigateToFile(node->path());
    });
    menu.addSeparator();
    menu.addAction(tr("Propiedades..."), this, [this, node]() {
        PropertiesDialog dialog(locationPath(*node), this);
        dialog.exec();
    });
    menu.addAction(tr("Eliminar..."), this, [this, node]() { deleteNode(node); });
    menu.exec(globalPos);
}

void DiskUsageDialog::populateLegend() {
    m_legend->clear();
    if (!m_root)
        return;

    QHash<FileCategory, qint64> totals;
    std::function<void(const std::shared_ptr<DiskUsageNode>&)> walk = [&](const std::shared_ptr<DiskUsageNode>& n) {
        if (!n->isDir) {
            totals[categorizeEntry(n->name, false)] += n->sizeBytes;
            return;
        }
        for (const auto& child : n->children)
            walk(child);
    };
    walk(m_root);

    const qint64 total = m_root->sizeBytes;
    for (FileCategory category : treemapAllCategories()) {
        if (category == FileCategory::Directory)
            continue; // directories never hold bytes of their own -- only their contents do
        const qint64 bytes = totals.value(category, 0);
        if (bytes <= 0)
            continue;

        QPixmap swatch(12, 12);
        swatch.fill(Qt::transparent);
        {
            QPainter painter(&swatch);
            painter.fillRect(0, 0, 12, 12, treemapCategoryColor(category));
            painter.setPen(QColor(0, 0, 0, 120));
            painter.drawRect(0, 0, 11, 11);
        }

        auto* item = new QListWidgetItem(QIcon(swatch),
                                          tr("%1: %2 (%3)").arg(treemapCategoryLabel(category),
                                                                 QLocale().formattedDataSize(bytes),
                                                                 formatPercent(bytes, total)));
        m_legend->addItem(item);
    }
}

void DiskUsageDialog::updateButtonStates() {
    const auto node = selectedTreeNode();
    m_openLocationButton->setEnabled(node && !node->isDir);
    m_deleteButton->setEnabled(node && node != m_root);
    m_propertiesButton->setEnabled(static_cast<bool>(node));
    m_goHereButton->setEnabled(static_cast<bool>(m_treemap->currentView()));
}

std::shared_ptr<DiskUsageNode> DiskUsageDialog::selectedTreeNode() const {
    QTreeWidgetItem* item = m_tree->currentItem();
    if (!item)
        return nullptr;
    return qvariant_cast<std::shared_ptr<DiskUsageNode>>(item->data(0, kNodeRole));
}

} // namespace rc::ui
