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
    enum Column { NameColumn = 0, ExtensionColumn, SizeColumn, ModifiedColumn, AttributesColumn, ColumnCount };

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

    /// Wired up automatically by QTableView::setSortingEnabled(true) -- clicking a column
    /// header calls this directly. Directories always sort before files regardless of
    /// column/direction (matching Explorer/Total Commander's default), and the synthetic
    /// ".." row (see addParentEntryIfApplicable()) is never touched -- it stays pinned at
    /// row 0. Marks are cleared: they're stored by row index (see m_markedRows), which a
    /// re-sort invalidates the same way a navigation already does.
    void sort(int column, Qt::SortOrder order = Qt::AscendingOrder) override;

private:
    /// Re-orders m_listing's entries according to m_sortColumn/m_sortOrder -- the actual
    /// comparator sort() above delegates to, also re-applied after every reload/
    /// reloadAsync so a freshly-loaded directory respects whatever the panel was already
    /// sorted by instead of resetting to insertion order.
    void applySort();
    /// Sorts `entries` in place (a leading ".." row, if present, stays first). Used on the freshly scanned
    /// vector so a folder with hundreds of thousands of entries is never copied just to be ordered.
    void sortEntries(QVector<filesystem::DirectoryEntry>& entries) const;
    /// Prepends a synthetic ".." row (filesystem::DirectoryEntry::isParentDir) to
    /// m_listing's entries when the just-loaded path has a parent directory to go up to
    /// (i.e. isn't a filesystem root). Called after every successful reload/reloadAsync,
    /// right before the model-reset signals so it's indistinguishable from a "real" row to
    /// everything downstream (rendering, EnterDirectory navigation -- "current/.." resolves
    /// correctly on its own) except the handful of call sites that explicitly check
    /// isParentDir to refuse marking/copying/deleting it.
    void addParentEntryIfApplicable();

    filesystem::DirectoryListing m_listing;
    QSet<int> m_markedRows;
    std::unique_ptr<filesystem::DirectoryScanner> m_scanner;
    int m_sortColumn = NameColumn;
    Qt::SortOrder m_sortOrder = Qt::AscendingOrder;
};

} // namespace rc::ui
