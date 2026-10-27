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
#include <QPaintDevice>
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

PanelItemDelegate::PanelItemDelegate(QObject* parent) : QStyledItemDelegate(parent) {
    m_iconTimer = new QTimer(this);
    m_iconTimer->setSingleShot(true);
    m_iconTimer->setInterval(15); // lets input/paint events run between two icon loads
    connect(m_iconTimer, &QTimer::timeout, this, &PanelItemDelegate::loadNextPendingIcon);
}

void PanelItemDelegate::loadNextPendingIcon() {
    if (m_iconQueue.isEmpty())
        return;
    const PendingIcon job = m_iconQueue.takeFirst();
    m_iconPending.remove(job.key);
    const QIcon icon = m_iconProvider.icon(QFileInfo(job.fullPath));
    const QPixmap pixmap = icon.pixmap(QSize(job.logicalSize, job.logicalSize), job.dpr);
    if (!pixmap.isNull()) {
        m_iconCache.insert(job.key, pixmap);
        emit thumbnailReady(); // repaint: the real icon replaces the generic one
    }
    if (!m_iconQueue.isEmpty())
        m_iconTimer->start();
}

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

    const bool modernMark = marked && m_theme.markedBackground.isValid();
    if (marked) {
        if (modernMark) {
            background = m_theme.markedBackground;
            foreground = m_theme.markedForeground;
        } else {
            foreground = m_theme.selectionBackground; // Classic: yellow text marks the file, panel bg stays
        }
    }
    if (isCursorRow) {
        // On a marked row the cursor must not hide the mark: keep the mark colours (a shade darker).
        background = modernMark ? m_theme.markedBackground.darker(120) : m_theme.selectionBackground;
        foreground = modernMark ? m_theme.markedForeground : m_theme.selectionForeground;
    }

    painter->save();
    painter->fillRect(option.rect, background);
    painter->setPen(foreground);
    QFont rowFont = effectiveFont();
    if (marked)
        rowFont.setBold(true); // not only colour: marked rows also read as such for colour-blind users
    painter->setFont(rowFont);
    if (modernMark && index.column() == 0)
        painter->fillRect(QRect(option.rect.left(), option.rect.top(), 5, option.rect.height()), QColor(0xE0, 0x6C, 0x00)); // accent bar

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
            const int iconSize = qMin(box, 40);
            const QPixmap& pix = iconPixmap(fullPath, entry.isDir, iconSize, painter->device()->devicePixelRatioF());
            painter->drawPixmap(QRect(boxRect.left() + (box - iconSize) / 2, boxRect.top() + (box - iconSize) / 2, iconSize, iconSize), pix);
        }
        textRect.setLeft(boxRect.right() + 10);
    } else if (m_theme.showIcons && model && index.column() == PanelTableModel::NameColumn) {
        const auto& entry = model->entryAt(index.row());
        const QString fullPath = QDir(model->currentPath()).filePath(entry.name);
        constexpr int kIconSize = 16;
        const QRect iconRect(textRect.left(), option.rect.top() + (option.rect.height() - kIconSize) / 2,
                              kIconSize, kIconSize);
        painter->drawPixmap(iconRect, iconPixmap(fullPath, entry.isDir, kIconSize, painter->device()->devicePixelRatioF()));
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
                    auto* pixmap = new QPixmap(image.isNull() ? QPixmap() : QPixmap::fromImage(image));
                    self->m_thumbCache.insert(key, pixmap, qMax(1, pixmap->width() * pixmap->height() * 4 / 1024));
                    emit self->thumbnailReady();
                },
                Qt::QueuedConnection);
        }));
    }
    return {};
}

const QPixmap& PanelItemDelegate::iconPixmap(const QString& fullPath, bool isDir, int logicalSize, qreal dpr) const {
    // Types whose icon lives inside the file itself (the real icon of an .exe, a shortcut's target...).
    // Deliberately NOT .lnk / .url / .appref-ms: resolving a shortcut's own icon follows its target and icon
    // path, which can point at a network share (\\attacker\share\x.ico) -- merely *listing* such a folder
    // would then make Windows contact that host and send the user's NTLM credentials. Shortcuts get the
    // generic shortcut icon instead; .exe/.ico/.cur/.ani/.scr/.msi carry their icon inside the local file.
    static const QSet<QString> perFileIconTypes = { QStringLiteral("exe"), QStringLiteral("ico"), QStringLiteral("cur"),
                                                     QStringLiteral("ani"), QStringLiteral("scr"), QStringLiteral("msi") };
    const QString sizeTag = QLatin1Char('@') + QString::number(logicalSize) + QLatin1Char('x') + QString::number(dpr);
    if (m_iconCache.size() > 4000)
        m_iconCache.clear();

    // Asking the shell for an icon costs milliseconds *each* -- measured: a folder with a dozen unseen
    // file types froze the window for ~200 ms on every visit. So nothing here waits for the shell:
    //  - folders share one generic folder icon, files start with one generic file icon;
    //  - the icon of each extension, and the real icon of files that carry their own (.exe, .lnk...),
    //    are queued and loaded one at a time from a timer, popping in as they arrive (the type icons
    //    jump the queue ahead of the per-file ones).
    const auto cached = [&](const QString& key) -> const QPixmap* {
        const auto it = m_iconCache.constFind(key);
        return it == m_iconCache.constEnd() ? nullptr : &it.value();
    };
    const auto basic = [&](const QString& key, QFileIconProvider::IconType type) -> const QPixmap& {
        if (const QPixmap* hit = cached(key))
            return *hit;
        return *m_iconCache.insert(key, m_iconProvider.icon(type).pixmap(QSize(logicalSize, logicalSize), dpr));
    };
    const auto enqueue = [&](const QString& path, const QString& key, bool urgent) {
        if (m_iconPending.contains(key))
            return;
        m_iconPending.insert(key);
        if (urgent)
            m_iconQueue.push_front({ path, key, logicalSize, dpr });
        else
            m_iconQueue.push_back({ path, key, logicalSize, dpr });
        if (m_iconTimer && !m_iconTimer->isActive())
            m_iconTimer->start();
    };

    if (isDir)
        return basic(QStringLiteral("<dir>") + sizeTag, QFileIconProvider::Folder);
    const QPixmap& fileIcon = basic(QStringLiteral("<file>") + sizeTag, QFileIconProvider::File);

    const QString suffix = QFileInfo(fullPath).suffix().toLower();
    const QString typeKey = QStringLiteral("*.") + suffix + sizeTag;
    // A not-yet-existing placeholder path makes the shell answer from the extension alone, without touching the disk.
    const QPixmap* typeIcon = suffix.isEmpty() ? nullptr : cached(typeKey);
    if (!typeIcon && !suffix.isEmpty())
        enqueue(QStringLiteral("placeholder.") + suffix, typeKey, /*urgent=*/true);

    if (perFileIconTypes.contains(suffix)) {
        const QString realKey = fullPath + sizeTag;
        if (const QPixmap* real = cached(realKey))
            return *real;
        enqueue(fullPath, realKey, /*urgent=*/false);
    }
    return typeIcon ? *typeIcon : fileIcon;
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
