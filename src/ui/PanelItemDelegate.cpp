// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/PanelItemDelegate.h"
#include "ui/PanelTableModel.h"

#include <QDir>
#include <QFileInfo>
#include <QSet>
#include <QImageReader>
#include "ui/ImageFormats.h"
#include <QPointer>
#include <QFile>
#include <QRunnable>
#include <QThreadPool>
#include <QHash>
#include <QPainter>

#include <algorithm>

namespace rc::ui {

namespace {

// Total-Commander-style per-extension coloring: a handful of built-in categories rather
// than a user-editable table. Hue is fixed per category; lightness flips with the panel
// background so the text stays legible on both dark (Classic blue) and light themes.
QColor categoryColor(const QString& suffix, const QColor& background) {
    static const QHash<QString, int> hueByExt = [] {
        QHash<QString, int> h;
        const auto add = [&h](int hue, std::initializer_list<const char*> exts) {
            for (const char* e : exts)
                h.insert(QString::fromLatin1(e), hue);
        };
        add(0, { "exe", "bat", "cmd", "com", "msi", "ps1", "sh", "scr" });                // red: executables
        add(30, { "zip", "7z", "rar", "tar", "gz", "bz2", "xz", "cab", "iso", "tgz" });   // orange: archives
        add(300, { "jpg", "jpeg", "png", "gif", "bmp", "tif", "tiff", "webp", "svg", "ico" }); // magenta: images
        add(200, { "mp3", "wav", "flac", "ogg", "mp4", "mkv", "avi", "mov", "wmv", "webm" });  // sky: media
        add(120, { "cpp", "h", "hpp", "c", "cs", "py", "js", "ts", "java", "rs", "go", "json", "xml", "cmake" }); // green: code
        return h;
    }();
    const auto it = hueByExt.constFind(suffix.toLower());
    if (it == hueByExt.constEnd())
        return {};
    const bool darkBackground = background.lightness() < 128;
    return QColor::fromHsl(it.value(), 200, darkBackground ? 175 : 70);
}

} // namespace

PanelItemDelegate::PanelItemDelegate(QObject* parent) : QStyledItemDelegate(parent) {}

void PanelItemDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option,
                               const QModelIndex& index) const {
    const auto* model = qobject_cast<const PanelTableModel*>(index.model());
    const bool marked = model && model->isMarked(index.row());
    const bool isCursorRow = option.state & QStyle::State_Selected;

    QColor background = m_theme.panelBackground;
    QColor foreground = m_theme.panelForeground;

    if (model) {
        const auto& entry = model->entryAt(index.row());
        // Attribute coloring across the whole row (not just the Name column) --
        // matches the original Norton Commander's own file-attribute coloring, and
        // makes a system/hidden file obvious at a glance regardless of which column
        // catches the eye first.
        if (entry.isSystem)
            foreground = m_theme.systemForeground;
        else if (entry.isHidden)
            foreground = m_theme.hiddenForeground;
        else if (index.column() == PanelTableModel::NameColumn && entry.isDir)
            foreground = m_theme.dirForeground;
        else if (!entry.isDir) {
            const QColor byType = categoryColor(QFileInfo(entry.name).suffix(), background);
            if (byType.isValid())
                foreground = byType;
        }
    }

    if (marked) {
        foreground = m_theme.selectionBackground; // yellow text marks the file, panel bg stays
    }
    if (isCursorRow) {
        background = m_theme.selectionBackground;
        foreground = m_theme.selectionForeground;
    }

    painter->save();
    painter->fillRect(option.rect, background);
    painter->setPen(foreground);
    painter->setFont(effectiveFont());

    const int padding = m_compact ? 2 : 4;
    QRect textRect = option.rect.adjusted(padding, 0, -padding, 0);

    if (m_thumbnails && model && index.column() == PanelTableModel::NameColumn) {
        const auto& entry = model->entryAt(index.row());
        const QString fullPath = QDir(model->currentPath()).filePath(entry.name);
        const int box = option.rect.height() - 8;
        const QRect boxRect(textRect.left(), option.rect.top() + 4, box, box);
        const QPixmap thumb = entry.isParentDir || entry.isDir ? QPixmap() : thumbnailFor(fullPath, entry.modified);
        if (!thumb.isNull()) {
            const QPixmap scaled = thumb.size().width() > box || thumb.size().height() > box
                                       ? thumb.scaled(box, box, Qt::KeepAspectRatio, Qt::SmoothTransformation)
                                       : thumb;
            painter->drawPixmap(boxRect.left() + (box - scaled.width()) / 2, boxRect.top() + (box - scaled.height()) / 2, scaled);
        } else {
            const QIcon& icon = iconFor(fullPath, entry.isDir);
            const int iconSize = qMin(box, 40);
            icon.paint(painter, QRect(boxRect.left() + (box - iconSize) / 2, boxRect.top() + (box - iconSize) / 2, iconSize, iconSize));
        }
        textRect.setLeft(boxRect.right() + 10);
    } else if (m_theme.showIcons && model && index.column() == PanelTableModel::NameColumn) {
        const auto& entry = model->entryAt(index.row());
        const QString fullPath = QDir(model->currentPath()).filePath(entry.name);
        const QIcon& icon = iconFor(fullPath, entry.isDir);
        constexpr int kIconSize = 16;
        const QRect iconRect(textRect.left(), option.rect.top() + (option.rect.height() - kIconSize) / 2,
                              kIconSize, kIconSize);
        icon.paint(painter, iconRect);
        textRect.setLeft(iconRect.right() + 6);
    }

    const QString text = index.data(Qt::DisplayRole).toString();
    painter->drawText(textRect, Qt::AlignVCenter | Qt::AlignLeft, text);
    painter->restore();
}

QPixmap PanelItemDelegate::thumbnailFor(const QString& fullPath, const QDateTime& modified) const {
    const QFileInfo info(fullPath);
    if (!isDecodableImageSuffix(info.suffix()) || info.size() > 64LL * 1024 * 1024)
        return {};

    const QString key = fullPath + QLatin1Char('|') + QString::number(modified.toMSecsSinceEpoch());
    if (const QPixmap* cached = m_thumbCache.object(key))
        return *cached;
    if (!m_thumbPending.contains(key)) {
        m_thumbPending.insert(key);
        QPointer<PanelItemDelegate> self(const_cast<PanelItemDelegate*>(this));
        QThreadPool::globalInstance()->start(QRunnable::create([self, fullPath, key]() {
            QImageReader reader(fullPath);
            reader.setAutoTransform(true);
            const QSize size = reader.size();
            if (size.isValid())
                reader.setScaledSize(size.scaled(112, 112, Qt::KeepAspectRatio)); // decode small: fast for big photos
            const QImage image = reader.read();
            QObject* target = self.data();
            if (!target)
                return; // the delegate (its panel) is gone: nothing to deliver to
            QMetaObject::invokeMethod(
                target,
                [self, key, image]() {
                    if (!self)
                        return;
                    self->m_thumbPending.remove(key);
                    // A failed decode is cached as an empty pixmap too, so it is not retried on every repaint.
                    self->m_thumbCache.insert(key, new QPixmap(image.isNull() ? QPixmap() : QPixmap::fromImage(image)));
                    emit self->thumbnailReady();
                },
                Qt::QueuedConnection);
        }));
    }
    return {};
}

const QIcon& PanelItemDelegate::iconFor(const QString& fullPath, bool isDir) const {
    static const QSet<QString> perFileIconTypes = { QStringLiteral("exe"), QStringLiteral("lnk"), QStringLiteral("ico"),
                                                     QStringLiteral("cur"), QStringLiteral("ani"), QStringLiteral("scr"),
                                                     QStringLiteral("msi"), QStringLiteral("url"), QStringLiteral("appref-ms") };
    const QString suffix = QFileInfo(fullPath).suffix().toLower();
    const QString key = (isDir || perFileIconTypes.contains(suffix)) ? fullPath
                                                                      : QStringLiteral("*.") + suffix;
    auto it = m_iconCache.constFind(key);
    if (it == m_iconCache.constEnd()) {
        if (m_iconCache.size() > 4000)
            m_iconCache.clear();
        it = m_iconCache.insert(key, m_iconProvider.icon(QFileInfo(fullPath)));
    }
    return it.value();
}

QSize PanelItemDelegate::sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const {
    QFontMetrics metrics(effectiveFont());
    const int iconSize = m_compact ? 14 : 16;
    const int contentHeight = m_theme.showIcons ? std::max(metrics.height(), iconSize) : metrics.height();
    if (m_thumbnails)
        return QSize(option.rect.width(), m_compact ? 48 : 64);
    return QSize(option.rect.width(), contentHeight + (m_compact ? 3 : 6));
}

QFont PanelItemDelegate::effectiveFont() const {
    if (!m_compact)
        return m_theme.monospaceFont;
    QFont font = m_theme.monospaceFont;
    // clamp rather than blindly subtract: a theme whose base size is already small (or a
    // custom-loaded bitmap font that only renders cleanly at specific sizes) shouldn't be
    // shrunk into illegibility or a fallback-font mismatch.
    font.setPointSize(std::max(7, font.pointSize() - 2));
    return font;
}

} // namespace rc::ui
