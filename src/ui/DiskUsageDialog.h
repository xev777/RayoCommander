// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "filesystem/DiskUsageScanner.h"

#include <QDialog>

#include <memory>

class QLabel;
class QListWidget;
class QProgressBar;
class QPushButton;
class QTreeWidget;
class QTreeWidgetItem;

namespace rc::ui {

class TreemapWidget;

/// "Espacio en disco": a visual proportional map (TreemapWidget) plus a conventional
/// expandable tree and a category-color legend, backed by a background
/// filesystem::DiskUsageScanner so scanning a large tree never freezes the window.
/// Mirrors SearchDialog/NcdDialog's accept-to-navigate convention: closing via "Ir a esta
/// carpeta" or "Abrir ubicación" accepts the dialog with chosenDirectory()/chosenFileName()
/// set, for the caller (MainWindow) to navigate the active panel there; Close/Esc rejects
/// without navigating.
class DiskUsageDialog : public QDialog {
    Q_OBJECT
public:
    explicit DiskUsageDialog(QString startDirectory, QWidget* parent = nullptr);
    ~DiskUsageDialog() override;

    QString chosenDirectory() const { return m_chosenDirectory; }
    QString chosenFileName() const { return m_chosenFileName; }

private:
    void startScan(const QString& path);
    void onScanProgress(qint64 bytesScanned, qint64 filesScanned, const QString& currentPath);
    void onScanPartialTree(std::shared_ptr<filesystem::DiskUsageNode> partialRoot);
    void onScanFinished(std::shared_ptr<filesystem::DiskUsageNode> root, bool wasCancelled);

    void chooseFolder();
    void rescan();
    void cancelScan();
    void goHere();
    void openLocationForSelection();
    void deleteSelection();
    void showPropertiesForSelection();

    void populateRootItem();
    void populateChildren(QTreeWidgetItem* item, const std::shared_ptr<filesystem::DiskUsageNode>& node);
    void onItemExpanded(QTreeWidgetItem* item);
    void onTreeSelectionChanged();
    void onTreemapViewChanged(std::shared_ptr<filesystem::DiskUsageNode> node);
    void onTreemapNodeSelected(std::shared_ptr<filesystem::DiskUsageNode> node);
    /// Expands whatever ancestors are needed and selects `node`'s tree item -- the
    /// tree-widget side of syncing selection with a single-click in the treemap.
    void selectNodeInTree(const std::shared_ptr<filesystem::DiskUsageNode>& node);
    void showTreemapContextMenu(std::shared_ptr<filesystem::DiskUsageNode> node, const QPoint& globalPos);
    void navigateToFile(const QString& absolutePath);
    void navigateToDirectory(const QString& absolutePath);
    void deleteNode(const std::shared_ptr<filesystem::DiskUsageNode>& node);
    void populateLegend();
    void updateButtonStates();

    std::shared_ptr<filesystem::DiskUsageNode> selectedTreeNode() const;

    QString m_startDirectory;
    std::unique_ptr<filesystem::DiskUsageScanner> m_scanner;
    std::shared_ptr<filesystem::DiskUsageNode> m_root;

    QLabel* m_pathLabel = nullptr;
    QLabel* m_freeSpaceLabel = nullptr;
    QLabel* m_statusLabel = nullptr;
    QProgressBar* m_progressBar = nullptr;
    QPushButton* m_chooseButton = nullptr;
    QPushButton* m_rescanButton = nullptr;
    QPushButton* m_cancelScanButton = nullptr;

    QTreeWidget* m_tree = nullptr;
    QListWidget* m_legend = nullptr;

    QLabel* m_breadcrumbLabel = nullptr;
    QPushButton* m_upButton = nullptr;
    TreemapWidget* m_treemap = nullptr;

    QPushButton* m_goHereButton = nullptr;
    QPushButton* m_openLocationButton = nullptr;
    QPushButton* m_deleteButton = nullptr;
    QPushButton* m_propertiesButton = nullptr;

    QString m_chosenDirectory;
    QString m_chosenFileName;
    // Breaks the tree<->treemap selection sync from ping-ponging: each direction sets this
    // before touching the other side, so the other's change handler short-circuits.
    bool m_syncingSelection = false;
};

} // namespace rc::ui
