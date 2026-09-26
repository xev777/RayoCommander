// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/PanelTableModel.h"

#include <QDir>
#include <QFileInfo>
#include <QLocale>

namespace rc::ui {

using filesystem::DirectoryEntry;

PanelTableModel::PanelTableModel(QObject* parent) : QAbstractTableModel(parent) {}

bool PanelTableModel::reload(const QString& path, bool includeHidden) {
    beginResetModel();
    const bool ok = m_listing.reload(path, includeHidden);
    m_markedRows.clear();
    if (ok)
        addParentEntryIfApplicable();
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
                    beginResetModel();
                    m_listing.setEntries(resolvedPath, std::move(entries));
                    m_markedRows.clear();
                    addParentEntryIfApplicable();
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

bool PanelTableModel::isMarked(int row) const {
    return m_markedRows.contains(row);
}

void PanelTableModel::toggleMarked(int row) {
    setMarked(row, !isMarked(row));
}

void PanelTableModel::setMarked(int row, bool marked) {
    if (marked)
        m_markedRows.insert(row);
    else
        m_markedRows.remove(row);
    emit dataChanged(index(row, 0), index(row, ColumnCount - 1));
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
