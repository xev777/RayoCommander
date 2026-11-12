// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "filesystem/DuplicateFinder.h"

#include <QDialog>

#include <atomic>

class QLabel;
class QPushButton;
class QSpinBox;
class QThread;
class QTreeWidget;
class QComboBox;

namespace rc::ui {

/// "Buscar duplicados": finds files with identical content under a folder and lets the user send the
/// extra copies to the Recycle Bin. At least one copy of every group is always kept.
class DuplicatesDialog : public QDialog {
    Q_OBJECT
public:
    explicit DuplicatesDialog(const QString& startFolder, QWidget* parent = nullptr);
    ~DuplicatesDialog() override;

signals:
    /// "Ir a la carpeta": the main window shows this folder in the active panel.
    void goToFolder(const QString& folder);

private:
    void chooseFolder();
    void startSearch();
    void showResults(const QVector<filesystem::DuplicateGroup>& groups);
    void markAllButOldest();
    void clearMarks();
    void trashMarked();
    void updateSummary();
    void setSearching(bool searching);

    QString m_folder;
    QLabel* m_folderLabel;
    QComboBox* m_minSize;
    QPushButton* m_searchButton;
    QPushButton* m_stopButton;
    QPushButton* m_trashButton;
    QPushButton* m_markButton;
    QPushButton* m_clearButton;
    QPushButton* m_goButton;
    QLabel* m_status;
    QTreeWidget* m_tree;
    QThread* m_thread = nullptr;
    std::atomic<bool> m_cancel{false};
};

} // namespace rc::ui
