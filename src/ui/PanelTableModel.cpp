// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/PanelTableModel.h"

#include <QDir>
#include <QUrl>
#include <QFileInfo>
#include <QLocale>

#include <algorithm>

namespace rc::ui {

using filesystem::DirectoryEntry;

PanelTableModel::PanelTableModel(QObject* parent) : QAbstractTableModel(parent) {}

bool PanelTableModel::reload(const QString& path, bool includeHidden) {
    beginResetModel();
    const bool ok = m_listing.reload(path, includeHidden);
    m_markedRows.clear();
    if (ok) {
        addParentEntryIfApplicable();
        applySort();
    }
    endResetModel();
    return ok;
}

void PanelTableModel::reloadAsync(const QString& path, bool includeHidden, std::function<void(bool)> onDone) {
    // Destroys any previous scanner first (its destructor cancels + waits), so a scan
    // superseded by a newer navigation never gets to apply its (by-then-stale) result --
    // Qt silently drops the queued finished() call once the scanner object is gone.
    m_scanner.reset();
    m_scanner = std::make_unique<filesystem::DirectoryScanner>(path, includeHidden, this);
    connect(m_scanner.get(), &filesystem::DirectoryScanner::finished, this,
            [this, onDone](bool ok, const QString& resolvedPath, QVector<filesystem::DirectoryEntry> entries,
                           bool /*wasCancelled*/) {
                if (ok) {
                    // Order the vector and put ".." in front *before* it becomes the model's data: doing it
                    // afterwards (copy for ".." + copy for the sort) tripled the memory of a huge folder.
                    sortEntries(entries);
                    if (!resolvedPath.isEmpty() && !QDir(resolvedPath).isRoot()) {
                        DirectoryEntry parent;
                        parent.name = QStringLiteral("..");
                        parent.isDir = true;
                        parent.isParentDir = true;
                        entries.prepend(std::move(parent));
                    }
                    beginResetModel();
                    m_listing.setEntries(resolvedPath, std::move(entries));
                    m_markedRows.clear();
                    endResetModel();
                }
                if (onDone)
                    onDone(ok);
            });
    m_scanner->start();
}

void PanelTableModel::addParentEntryIfApplicable() {
    if (m_listing.path().isEmpty() || QDir(m_listing.path()).isRoot())
        return; // nowhere to go up to -- a drive root ("C:/", "/") never gets a ".." row

    DirectoryEntry parent;
    parent.name = QStringLiteral("..");
    parent.isDir = true;
    parent.isParentDir = true;

    QVector<DirectoryEntry> withParent;
    withParent.reserve(m_listing.entries().size() + 1);
    withParent.push_back(std::move(parent));
    withParent += m_listing.entries();
    m_listing.setEntries(m_listing.path(), std::move(withParent));
}

void PanelTableModel::sort(int column, Qt::SortOrder order) {
    beginResetModel();
    m_sortColumn = column;
    m_sortOrder = order;
    m_markedRows.clear(); // marks are by row index -- a re-sort invalidates them, same as a navigation
    applySort();
    endResetModel();
}

void PanelTableModel::sortEntries(QVector<DirectoryEntry>& entries) const {
    if (entries.isEmpty())
        return;
    // The synthetic ".." row (if present) is always entries[0] -- see addParentEntryIfApplicable() --
    // and stays pinned there, untouched by sorting.
    const bool hasParent = entries.first().isParentDir;
    const int column = m_sortColumn;
    const bool ascending = m_sortOrder == Qt::AscendingOrder;
    std::stable_sort(entries.begin() + (hasParent ? 1 : 0), entries.end(), [column, ascending](const DirectoryEntry& a, const DirectoryEntry& b) {
        // Directories always grouped before files regardless of column/direction --
        // matches Explorer/Total Commander's own default "carpetas primero" behavior.
        if (a.isDir != b.isDir)
            return a.isDir;

        int relative = 0;
        switch (column) {
        case SizeColumn:
            relative = a.sizeBytes < b.sizeBytes ? -1 : (a.sizeBytes > b.sizeBytes ? 1 : 0);
            break;
        case ModifiedColumn:
            relative = a.modified < b.modified ? -1 : (a.modified > b.modified ? 1 : 0);
            break;
        case ExtensionColumn:
            {
                // Text after the last dot (QFileInfo::suffix() without building two QFileInfo per comparison).
                const auto suffixOf = [](const QString& name) {
                    const int dot = name.lastIndexOf(QLatin1Char('.'));
                    return dot < 0 ? QStringView() : QStringView(name).mid(dot + 1);
                };
                relative = suffixOf(a.name).compare(suffixOf(b.name), Qt::CaseInsensitive);
            }
            break;
        default:
            break; // NameColumn and AttributesColumn both fall back to the name tiebreak below
        }
        if (relative == 0)
            relative = a.name.compare(b.name, Qt::CaseInsensitive);
        return ascending ? relative < 0 : relative > 0;
    });

}

void PanelTableModel::applySort() {
    QVector<DirectoryEntry> entries = m_listing.entries(); // one copy, only for a user-initiated re-sort
    sortEntries(entries);
    m_listing.setEntries(m_listing.path(), std::move(entries));
}

Qt::ItemFlags PanelTableModel::flags(const QModelIndex& index) const {
    if (!index.isValid())
        return Qt::ItemIsDropEnabled; // the empty area under the rows: drop into the current folder
    Qt::ItemFlags f = QAbstractTableModel::flags(index);
    if (index.row() >= m_listing.entries().size())
        return f;
    const DirectoryEntry& entry = m_listing.entries().at(index.row());
    if (!entry.isParentDir)
        f |= Qt::ItemIsDragEnabled; // ".." is a way out of the folder, not something to carry away
    if (entry.isDir)
        f |= Qt::ItemIsDropEnabled; // a folder row (".." included: that means "into the parent folder")
    return f;
}

QStringList PanelTableModel::mimeTypes() const {
    return { QStringLiteral("text/uri-list") };
}

QMimeData* PanelTableModel::mimeDataForRows(const QVector<int>& rows) const {
    QList<QUrl> urls;
    for (int row : rows) {
        if (row < 0 || row >= m_listing.entries().size() || m_listing.entries().at(row).isParentDir)
            continue;
        urls << QUrl::fromLocalFile(QDir(m_listing.path()).filePath(m_listing.entries().at(row).name));
    }
    if (urls.isEmpty())
        return nullptr;
    auto* mime = new QMimeData;
    mime->setUrls(urls);
    return mime;
}

QMimeData* PanelTableModel::mimeData(const QModelIndexList& indexes) const {
    QSet<int> seen;
    QVector<int> rows;
    for (const QModelIndex& index : indexes) {
        if (index.isValid() && !seen.contains(index.row())) {
            seen.insert(index.row());
            rows.push_back(index.row());
        }
    }
    return mimeDataForRows(rows);
}

QString PanelTableModel::dropTargetDirectory(const QModelIndex& parent) const {
    if (parent.isValid() && parent.row() < m_listing.entries().size()) {
        const DirectoryEntry& entry = m_listing.entries().at(parent.row());
        if (entry.isDir)
            return entry.isParentDir ? QFileInfo(m_listing.path()).absolutePath()
                                     : QDir(m_listing.path()).filePath(entry.name);
    }
    return m_listing.path();
}

bool PanelTableModel::canDropMimeData(const QMimeData* data, Qt::DropAction action, int, int, const QModelIndex& parent) const {
    if (!data || !data->hasUrls() || (action != Qt::CopyAction && action != Qt::MoveAction))
        return false;
    if (parent.isValid() && parent.row() < m_listing.entries().size() && !m_listing.entries().at(parent.row()).isDir)
        return false; // dropping onto a plain file means nothing
    for (const QUrl& url : data->urls()) {
        if (url.isLocalFile())
            return true; // at least one real file/folder (web links and the like are not ours to handle)
    }
    return false;
}

bool PanelTableModel::dropMimeData(const QMimeData* data, Qt::DropAction action, int row, int column, const QModelIndex& parent) {
    if (!canDropMimeData(data, action, row, column, parent))
        return false;
    QStringList paths;
    for (const QUrl& url : data->urls()) {
        if (url.isLocalFile())
            paths << url.toLocalFile();
    }
    const QString destination = dropTargetDirectory(parent);
    if (paths.isEmpty() || destination.isEmpty())
        return false;
    emit filesDropped(paths, destination, action == Qt::MoveAction);
    return true;
}

bool PanelTableModel::isMarked(int row) const {
    return m_markedRows.contains(row);
}

void PanelTableModel::toggleMarked(int row) {
    setMarked(row, !isMarked(row));
}

void PanelTableModel::setNameFilter(const QString& text) {
    m_nameFilter = text.trimmed();
    m_nameFilterRegex = QRegularExpression();
    if (m_nameFilter.contains(QLatin1Char('*')) || m_nameFilter.contains(QLatin1Char('?')))
        m_nameFilterRegex = QRegularExpression(QRegularExpression::wildcardToRegularExpression(m_nameFilter),
                                               QRegularExpression::CaseInsensitiveOption);
    // Whatever was marked and is now hidden is unmarked: marks must always be visible things.
    QVector<int> hidden;
    for (int row : std::as_const(m_markedRows)) {
        if (isFilteredOut(row))
            hidden.append(row);
    }
    setMarkedRows(hidden, false);
}

bool PanelTableModel::isFilteredOut(int row) const {
    if (m_nameFilter.isEmpty() || row < 0 || row >= m_listing.entries().size())
        return false;
    const filesystem::DirectoryEntry& entry = m_listing.entries().at(row);
    if (entry.isParentDir)
        return false;
    if (m_nameFilterRegex.isValid() && !m_nameFilterRegex.pattern().isEmpty())
        return !m_nameFilterRegex.match(entry.name).hasMatch();
    return !entry.name.contains(m_nameFilter, Qt::CaseInsensitive);
}

void PanelTableModel::setMarked(int row, bool marked) {
    if (marked && isFilteredOut(row))
        return; // hidden by the quick filter: never markable
    if (marked)
        m_markedRows.insert(row);
    else
        m_markedRows.remove(row);
    emit dataChanged(index(row, 0), index(row, ColumnCount - 1));
}

void PanelTableModel::setMarkedRows(const QVector<int>& rows, bool marked) {
    int first = -1, last = -1;
    for (int row : rows) {
        if (row < 0 || row >= rowCount() || (marked && isFilteredOut(row)))
            continue;
        const bool changed = marked ? !m_markedRows.contains(row) : m_markedRows.contains(row);
        if (!changed)
            continue;
        if (marked)
            m_markedRows.insert(row);
        else
            m_markedRows.remove(row);
        first = first < 0 ? row : qMin(first, row);
        last = qMax(last, row);
    }
    if (first >= 0)
        emit dataChanged(index(first, 0), index(last, ColumnCount - 1));
}

void PanelTableModel::clearMarks() {
    if (m_markedRows.isEmpty())
        return;
    m_markedRows.clear();
    emit dataChanged(index(0, 0), index(rowCount() - 1, ColumnCount - 1));
}

qint64 PanelTableModel::markedSizeBytes() const {
    qint64 total = 0;
    for (int row : m_markedRows) {
        if (row >= 0 && row < m_listing.entries().size() && !m_listing.entries().at(row).isDir)
            total += m_listing.entries().at(row).sizeBytes;
    }
    return total;
}

int PanelTableModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : static_cast<int>(m_listing.entries().size());
}

int PanelTableModel::columnCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : ColumnCount;
}

QVariant PanelTableModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() >= m_listing.entries().size())
        return {};

    const DirectoryEntry& entry = m_listing.entries().at(index.row());

    if (role == Qt::DisplayRole) {
        switch (index.column()) {
        case NameColumn:
            return entry.isDir ? QStringLiteral("[%1]").arg(entry.name) : entry.name;
        case ExtensionColumn:
            // A directory (including "..") has no meaningful extension of its own; a
            // dotfile like ".gitignore" has no *name* left once its "extension" is
            // stripped, so QFileInfo::suffix() -- which agrees -- is left blank there too
            // rather than showing a confusing lone-dot artifact.
            return entry.isDir ? QString() : QFileInfo(entry.name).suffix();
        case SizeColumn:
            return entry.isDir ? QStringLiteral("<DIR>") : QLocale().formattedDataSize(entry.sizeBytes);
        case ModifiedColumn:
            return entry.modified.toString(QStringLiteral("yyyy-MM-dd HH:mm"));
        case AttributesColumn: {
            if (entry.isParentDir)
                return QString();
            // Total-Commander-style compact flags: only the ones DirectoryEntry actually
            // tracks, each shown only when set, so an ordinary file/folder just prints
            // "" instead of a wall of dashes.
            QString flags;
            if (entry.isReadOnly)
                flags += QLatin1Char('R');
            if (entry.isHidden)
                flags += QLatin1Char('H');
            if (entry.isSystem)
                flags += QLatin1Char('S');
            if (entry.isSymlinkOrJunction)
                flags += QLatin1Char('L');
            return flags;
        }
        default:
            return {};
        }
    }

    return {};
}

QVariant PanelTableModel::headerData(int section, Qt::Orientation orientation, int role) const {
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole)
        return {};
    switch (section) {
    case NameColumn:
        return tr("Nombre");
    case ExtensionColumn:
        return tr("Ext.");
    case SizeColumn:
        return tr("Tamaño");
    case ModifiedColumn:
        return tr("Modificado");
    case AttributesColumn:
        return tr("Atrib.");
    default:
        return {};
    }
}

} // namespace rc::ui
