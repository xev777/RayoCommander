// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "filesystem/DirectoryListing.h"
#include "filesystem/DirectoryScanner.h"

#include <QAbstractTableModel>
#include <QSet>

#include <functional>
#include <memory>

namespace rc::ui {

/// Wraps a filesystem::DirectoryListing as a Qt item model so QTableView gets free,
/// correct keyboard navigation/selection semantics (arrow keys, Home/End, PgUp/PgDn)
/// instead of reimplementing them by hand.
class PanelTableModel : public QAbstractTableModel {
    Q_OBJECT
public:
    enum Column { NameColumn = 0, SizeColumn, ModifiedColumn, ColumnCount };

    explicit PanelTableModel(QObject* parent = nullptr);

    bool reload(const QString& path, bool includeHidden = true);

    /// Non-blocking counterpart to reload(): enumerates `path` on a background thread
    /// (filesystem::DirectoryScanner) so navigating into a folder with hundreds of
    /// thousands of entries never stalls the UI thread. `onDone(ok)` fires once, on the
    /// UI thread, when the scan completes (or fails to -- `path` doesn't exist/isn't
    /// readable). Calling this again before a previous call finishes cancels the earlier
    /// scan; its result, if already in flight, is discarded rather than applied.
    void reloadAsync(const QString& path, bool includeHidden = true, std::function<void(bool ok)> onDone = nullptr);

    const QString& currentPath() const { return m_listing.path(); }
    const filesystem::DirectoryEntry& entryAt(int row) const { return m_listing.entries().at(row); }

    bool isMarked(int row) const;
    void toggleMarked(int row);
    void setMarked(int row, bool marked);
    void clearMarks();
    int markedCount() const { return m_markedRows.size(); }
    qint64 markedSizeBytes() const;

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    int columnCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override;

private:
    filesystem::DirectoryListing m_listing;
    QSet<int> m_markedRows;
    std::unique_ptr<filesystem::DirectoryScanner> m_scanner;
};

} // namespace rc::ui
