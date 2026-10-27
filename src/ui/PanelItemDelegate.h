// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "ui/theme/Theme.h"

#include <QCache>
#include <QFileIconProvider>
#include <QHash>
#include <QIcon>
#include <QPixmap>
#include <QSet>
#include <QStyledItemDelegate>
#include <QTimer>
#include <QVector>

namespace rc::ui {

/// Paints panel cells from the active Theme instead of the platform style, so the
/// Classic theme's retro colors (and later Dark/Light) apply uniformly. Distinguishes:
/// the current-row highlight (cursor position), marked/selected rows (yellow, like NC's
/// Insert-marked files), directories from plain files, and -- like the original Norton
/// Commander's own attribute coloring -- hidden and Windows system-protected files from
/// ordinary ones. Modern (Dark/Light) themes also draw a small file/folder icon in the
/// Name column, Explorer-style; Classic stays pure text.
class PanelItemDelegate : public QStyledItemDelegate {
    Q_OBJECT
public:
    explicit PanelItemDelegate(QObject* parent = nullptr);

    void setTheme(const Theme& theme) { m_theme = theme; }

    /// "Modo compacto" (Options -> Configuración): shrinks the row font a couple of
    /// points and tightens row padding so more entries fit on screen at once, at the
    /// cost of readability -- independent of which color theme is active.
    void setCompact(bool compact) { m_compact = compact; }

    /// "Miniaturas" view mode: rows become tall and the Name cell shows a real thumbnail for image
    /// files (loaded off the UI thread, cached) or a large icon for everything else.
    void setThumbnails(bool on) { m_thumbnails = on; }
    bool thumbnails() const { return m_thumbnails; }

    /// Forget every cached icon and thumbnail (used by "Refrescar": picks up changed icons/images).
    void clearCaches() {
        m_iconCache.clear();
        m_iconQueue.clear();
        m_iconPending.clear();
        m_thumbCache.clear();
        m_thumbPending.clear();
    }

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override;

signals:
    /// A thumbnail finished loading in the background: the owner repaints the view.
    void thumbnailReady();

private:
    /// Cached thumbnail for an image file, or a null pixmap while it is still loading (a background
    /// load is started the first time it is asked for).
    QPixmap thumbnailFor(const QString& fullPath, const QDateTime& modified) const;

    /// m_theme.monospaceFont, shrunk when m_compact is set. A couple of points rather
    /// than a fixed absolute size so it still scales sensibly relative to whatever each
    /// theme's own base font size is (Classic's bitmap font vs. a proportional system
    /// UI font read very differently at the same point size).
    QFont effectiveFont() const;

    Theme m_theme;
    bool m_compact = false;
    bool m_thumbnails = false;
    mutable QCache<QString, QPixmap> m_thumbCache{ 16 * 1024 }; // cost in KB: at most ~16 MB of thumbnails
    mutable QSet<QString> m_thumbPending;
    mutable QFileIconProvider m_iconProvider;
    /// QFileIconProvider::icon() hits the shell on every call, and paint() runs for every
    /// visible cell on every repaint (scrolling, cursor moves) -- so resolved icons are cached.
    /// Keyed per extension for ordinary files, per path for folders and for types whose icon is
    /// embedded in the file itself (.exe, .lnk, ...). Cleared when it grows past a few thousand.
    ///
    /// What is cached is the *pixmap* at the size actually drawn, not the QIcon: painting a shell
    /// QIcon re-renders it on every call (measured ~6 ms per cell), which made every repaint while
    /// browsing a big folder stutter; drawing a ready-made QPixmap costs microseconds.
    mutable QHash<QString, QPixmap> m_iconCache;
    /// Real per-file icons (.exe, .lnk...) waiting their turn: they are loaded one at a time from a
    /// timer on the UI thread (shell icon extraction is not safe to run on a worker thread -- it hung
    /// the app when tried), so a screenful of new executables never freezes the window in one go.
    struct PendingIcon {
        QString fullPath;
        QString key;
        int logicalSize;
        qreal dpr;
    };
    mutable QVector<PendingIcon> m_iconQueue;
    mutable QSet<QString> m_iconPending;
    QTimer* m_iconTimer = nullptr;
    void loadNextPendingIcon();
    const QPixmap& iconPixmap(const QString& fullPath, bool isDir, int logicalSize, qreal dpr) const;
};

} // namespace rc::ui
