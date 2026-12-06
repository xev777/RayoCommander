// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "filesystem/DirectoryListing.h"
#include "filesystem/DirectoryScanner.h"

#include <QAbstractTableModel>
#include <QMimeData>
#include <QRegularExpression>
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

    /// Quick filter by name (Ctrl+F): plain text matches anywhere in the name, ignoring case; "*" and "?" work
    /// as wildcards. Rows that do not match are "filtered out": the views hide them and they can never be
    /// marked, so an operation can never touch a file the user is not seeing. ".." always stays.
    void setNameFilter(const QString& text);
    const QString& nameFilter() const { return m_nameFilter; }
    bool isFilteredOut(int row) const;

    bool isMarked(int row) const;
    void toggleMarked(int row);
    void setMarked(int row, bool marked);
    /// Marks/unmarks many rows with one change notification (SelectAll, rubber band, filter): per-row
    /// notifications made the status bar recount every row each time, O(n^2) on big folders.
    void setMarkedRows(const QVector<int>& rows, bool marked);
    void clearMarks();
    int markedCount() const { return m_markedRows.size(); }
    qint64 markedSizeBytes() const;

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    int columnCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override;

    // ---- Drag & drop: rows can be dragged out (to the other panel, to Explorer, to any app that takes
    // files) and files dropped in -- onto a folder row to put them inside it, anywhere else to put them in
    // the folder shown. The model never touches the files: it reports the drop through filesDropped() and
    // the window runs the transfer through the normal queue (conflicts, free-space check, undo...).
    Qt::ItemFlags flags(const QModelIndex& index) const override;
    QStringList mimeTypes() const override;
    QMimeData* mimeData(const QModelIndexList& indexes) const override;
    /// File URLs of exactly these rows (".." is skipped). Ownership passes to the caller.
    QMimeData* mimeDataForRows(const QVector<int>& rows) const;
    Qt::DropActions supportedDropActions() const override { return Qt::CopyAction | Qt::MoveAction; }
    Qt::DropActions supportedDragActions() const override { return Qt::CopyAction | Qt::MoveAction; }
    bool canDropMimeData(const QMimeData* data, Qt::DropAction action, int row, int column, const QModelIndex& parent) const override;
    bool dropMimeData(const QMimeData* data, Qt::DropAction action, int row, int column, const QModelIndex& parent) override;
    /// The folder a drop at `parent` (invalid = empty area) would land in.
    QString dropTargetDirectory(const QModelIndex& parent) const;

    /// Wired up automatically by QTableView::setSortingEnabled(true) -- clicking a column
    /// header calls this directly. Directories always sort before files regardless of
    /// column/direction (matching Explorer/Total Commander's default), and the synthetic
    /// ".." row (see addParentEntryIfApplicable()) is never touched -- it stays pinned at
    /// row 0. Marks are cleared: they're stored by row index (see m_markedRows), which a
    /// re-sort invalidates the same way a navigation already does.
    void sort(int column, Qt::SortOrder order = Qt::AscendingOrder) override;

signals:
    /// Files were dropped on the panel. `move` is true for a Move drop action.
    void filesDropped(const QStringList& paths, const QString& destinationDir, bool move);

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
    QString m_nameFilter;
    QRegularExpression m_nameFilterRegex; // set only when the filter has wildcards
    std::unique_ptr<filesystem::DirectoryScanner> m_scanner;
    int m_sortColumn = NameColumn;
    Qt::SortOrder m_sortOrder = Qt::AscendingOrder;
};

} // namespace rc::ui
