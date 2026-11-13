// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDialog>

#include <atomic>

class QLabel;
class QListWidget;
class QPushButton;
class QThread;

namespace rc::ui {

/// "Buscar carpetas vacías": lists folders with no files at all (directly or inside) under a folder and
/// sends the ones the user keeps ticked to the Recycle Bin.
class EmptyFoldersDialog : public QDialog {
    Q_OBJECT
public:
    explicit EmptyFoldersDialog(const QString& startFolder, QWidget* parent = nullptr);
    ~EmptyFoldersDialog() override;

private:
    void chooseFolder();
    void startSearch();
    void showResults(const QStringList& folders);
    void setAll(bool checked);
    void trashChecked();
    void updateButtons();

    QString m_folder;
    QLabel* m_folderLabel;
    QLabel* m_status;
    QListWidget* m_list;
    QPushButton* m_searchButton;
    QPushButton* m_stopButton;
    QPushButton* m_trashButton;
    QThread* m_thread = nullptr;
    std::atomic<bool> m_cancel{false};
};

} // namespace rc::ui
