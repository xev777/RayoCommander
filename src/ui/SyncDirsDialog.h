// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "filesystem/DirectorySync.h"

#include <QDialog>
#include <QStringList>
#include <QVector>

#include <memory>

class QCheckBox;
class QLabel;
class QPushButton;
class QTableWidget;

namespace rc::ui {

/// Total-Commander-style "Synchronize directories": compares the two panels' folders
/// recursively (on a worker thread), lists every difference, and copies the checked ones
/// in the direction the comparison implies (only-on-one-side / newer-wins). Deliberately
/// never deletes anything -- a sync that can silently remove files is a data-loss risk
/// this app doesn't take; "only on one side" always means "copy it across".
class SyncDirsDialog : public QDialog {
    Q_OBJECT
public:
    /// One batch of files sharing a destination folder, ready for MainWindow::startTransfer.
    struct Transfer {
        QStringList sources;
        QString destinationDir;
        bool toRight;
    };

    SyncDirsDialog(const QString& leftRoot, const QString& rightRoot, QWidget* parent = nullptr);
    ~SyncDirsDialog() override;

    /// Valid after exec() returns Accepted.
    const QVector<Transfer>& transfers() const { return m_transfers; }

private:
    void startCompare();
    void populate();
    void applyFilters();
    void acceptSync();

    QString m_left;
    QString m_right;
    QVector<filesystem::SyncItem> m_items;
    QVector<Transfer> m_transfers;
    // Shared with the worker thread, which can outlive this dialog by a few entries.
    std::shared_ptr<std::atomic<bool>> m_cancel = std::make_shared<std::atomic<bool>>(false);
    bool m_comparing = false;

    QTableWidget* m_table;
    QLabel* m_summary;
    QCheckBox* m_showEqual;
    QCheckBox* m_showOnlyLeft;
    QCheckBox* m_showOnlyRight;
    QCheckBox* m_showNewer;
    QPushButton* m_syncButton;
};

} // namespace rc::ui
