// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/TreemapWidget.h"

#include <QContextMenuEvent>
#include <QFileInfo>
#include <QLinearGradient>
#include <QLocale>
#include <QMouseEvent>
#include <QPainter>
#include <QPen>
#include <QSet>
#include <QToolTip>

#include <algorithm>
#include <limits>
#include <numeric>

namespace rc::ui {

using filesystem::DiskUsageNode;

FileCategory categorizeEntry(const QString& name, bool isDir) {
    if (isDir)
        return FileCategory::Directory;

    const QString ext = QFileInfo(name).suffix().toLower();
    static const QSet<QString> kImages = { QStringLiteral("jpg"), QStringLiteral("jpeg"), QStringLiteral("png"),
                                            QStringLiteral("gif"), QStringLiteral("bmp"), QStringLiteral("svg"),
                                            QStringLiteral("webp"), QStringLiteral("ico"), QStringLiteral("tiff"),
                                            QStringLiteral("heic") };
    static const QSet<QString> kVideos = { QStringLiteral("mp4"), QStringLiteral("mkv"), QStringLiteral("avi"),
                                            QStringLiteral("mov"), QStringLiteral("wmv"), QStringLiteral("flv"),
                                            QStringLiteral("webm"), QStringLiteral("m4v") };
    static const QSet<QString> kAudio = { QStringLiteral("mp3"), QStringLiteral("wav"), QStringLiteral("flac"),
                                           QStringLiteral("aac"), QStringLiteral("ogg"), QStringLiteral("wma"),
                                           QStringLiteral("m4a") };
    static const QSet<QString> kDocuments = { QStringLiteral("pdf"), QStringLiteral("doc"), QStringLiteral("docx"),
                                               QStringLiteral("xls"), QStringLiteral("xlsx"), QStringLiteral("ppt"),
                                               QStringLiteral("pptx"), QStringLiteral("txt"), QStringLiteral("csv"),
                                               QStringLiteral("odt"), QStringLiteral("ods"), QStringLiteral("md") };
    static const QSet<QString> kArchives = { QStringLiteral("zip"), QStringLiteral("rar"), QStringLiteral("7z"),
                                              QStringLiteral("tar"), QStringLiteral("gz"), QStringLiteral("bz2"),
                                              QStringLiteral("xz"), QStringLiteral("iso") };
    static const QSet<QString> kCode = { QStringLiteral("cpp"), QStringLiteral("h"), QStringLiteral("hpp"),
                                          QStringLiteral("c"), QStringLiteral("cs"), QStringLiteral("py"),
                                          QStringLiteral("js"), QStringLiteral("ts"), QStringLiteral("java"),
                                          QStringLiteral("go"), QStringLiteral("rs"), QStringLiteral("php"),
                                          QStringLiteral("rb"), QStringLiteral("json"), QStringLiteral("xml"),
                                          QStringLiteral("html"), QStringLiteral("css"), QStringLiteral("sh"),
                                          QStringLiteral("ps1") };
    static const QSet<QString> kExecutables = { QStringLiteral("exe"), QStringLiteral("msi"), QStringLiteral("dll"),
                                                 QStringLiteral("sys"), QStringLiteral("bat"), QStringLiteral("com"),
                                                 QStringLiteral("app") };

    if (kImages.contains(ext))
        return FileCategory::Image;
    if (kVideos.contains(ext))
        return FileCategory::Video;
    if (kAudio.contains(ext))
        return FileCategory::Audio;
    if (kDocuments.contains(ext))
        return FileCategory::Document;
    if (kArchives.contains(ext))
        return FileCategory::Archive;
    if (kCode.contains(ext))
        return FileCategory::Code;
    if (kExecutables.contains(ext))
        return FileCategory::Executable;
    return FileCategory::Other;
}

QColor treemapCategoryColor(FileCategory category) {
    switch (category) {
    case FileCategory::Directory:
        return QColor(0x4C, 0x6E, 0xF5);
    case FileCategory::Image:
        return QColor(0x37, 0xB2, 0x4D);
    case FileCategory::Video:
        return QColor(0x9C, 0x36, 0xB5);
    case FileCategory::Audio:
        return QColor(0x12, 0xB5, 0xB0);
    case FileCategory::Document:
        return QColor(0xF5, 0xA6, 0x23);
    case FileCategory::Archive:
        return QColor(0xE8, 0x59, 0x0C);
    case FileCategory::Code:
        return QColor(0x5C, 0x6B, 0xC0);
    case FileCategory::Executable:
        return QColor(0xE0, 0x31, 0x31);
    case FileCategory::Other:
        break;
    }
    return QColor(0x86, 0x8E, 0x96);
}

QString treemapCategoryLabel(FileCategory category) {
    switch (category) {
    case FileCategory::Directory:
        return TreemapWidget::tr("Carpetas");
    case FileCategory::Image:
        return TreemapWidget::tr("Imágenes");
    case FileCategory::Video:
        return TreemapWidget::tr("Vídeo");
    case FileCategory::Audio:
        return TreemapWidget::tr("Audio");
    case FileCategory::Document:
        return TreemapWidget::tr("Documentos");
    case FileCategory::Archive:
        return TreemapWidget::tr("Archivos comprimidos");
    case FileCategory::Code:
        return TreemapWidget::tr("Código fuente");
    case FileCategory::Executable:
        return TreemapWidget::tr("Ejecutables");
    case FileCategory::Other:
        break;
    }
    return TreemapWidget::tr("Otros");
}

const QVector<FileCategory>& treemapAllCategories() {
    static const QVector<FileCategory> kAll = {
        FileCategory::Directory, FileCategory::Image,    FileCategory::Video,      FileCategory::Audio,
        FileCategory::Document,  FileCategory::Archive,  FileCategory::Code,       FileCategory::Executable,
        FileCategory::Other,
    };
    return kAll;
}

namespace {

// Squarified treemap layout (Bruls/Huizing/van Wijk 1999): greedily grows a "row" of
// rectangles along the container's shorter side for as long as doing so keeps improving
// the worst aspect ratio among the row's items, then starts a new row in the remaining
// space. `items` must already be scaled so their sum equals rect.width()*rect.height().
qreal worstAspectRatio(const QVector<qreal>& row, qreal length) {
    if (row.isEmpty() || length <= 0)
        return std::numeric_limits<qreal>::max();
    qreal sum = 0;
    qreal maxV = row.first();
    qreal minV = row.first();
    for (qreal v : row) {
        sum += v;
        maxV = std::max(maxV, v);
        minV = std::min(minV, v);
    }
    if (sum <= 0 || minV <= 0)
        return std::numeric_limits<qreal>::max();
    const qreal length2 = length * length;
    return std::max((length2 * maxV) / (sum * sum), (sum * sum) / (length2 * minV));
}

QVector<QRectF> squarify(const QVector<qreal>& items, QRectF rect) {
    QVector<QRectF> result;
    result.reserve(items.size());
    int start = 0;
    while (start < items.size()) {
        if (rect.width() <= 0.5 || rect.height() <= 0.5)
            break;

        const bool tall = rect.height() > rect.width(); // true: strip spans the full width
        const qreal side = tall ? rect.width() : rect.height();

        QVector<qreal> row;
        qreal bestWorst = std::numeric_limits<qreal>::max();
        int i = start;
        for (; i < items.size(); ++i) {
            QVector<qreal> testRow = row;
            testRow.push_back(items[i]);
            const qreal worst = worstAspectRatio(testRow, side);
            if (worst <= bestWorst) {
                row = testRow;
                bestWorst = worst;
            } else {
                break;
            }
        }
        if (row.isEmpty()) {
            row.push_back(items[i]);
            ++i;
        }

        qreal rowSum = 0;
        for (qreal v : row)
            rowSum += v;

        if (tall) {
            const qreal stripHeight = rect.width() > 0 ? rowSum / rect.width() : 0;
            qreal cx = rect.left();
            for (qreal a : row) {
                const qreal w = stripHeight > 0 ? a / stripHeight : 0;
                result.push_back(QRectF(cx, rect.top(), w, stripHeight));
                cx += w;
            }
            rect.setTop(rect.top() + stripHeight);
        } else {
            const qreal stripWidth = rect.height() > 0 ? rowSum / rect.height() : 0;
            qreal cy = rect.top();
            for (qreal a : row) {
                const qreal h = stripWidth > 0 ? a / stripWidth : 0;
                result.push_back(QRectF(rect.left(), cy, stripWidth, h));
                cy += h;
            }
            rect.setLeft(rect.left() + stripWidth);
        }
        start = i;
    }
    return result;
}

// How eagerly the map auto-expands nested folders on its own, as opposed to waiting for
// the user to double-click into one. Even a depth-3/55px cutoff still left two levels of
// auto-nesting visible on a real, large tree (a whole C:\, say) -- folders big enough to
// clear 55px commonly have their own subfolders big enough to clear it too, so the
// default view was still a dense mosaic instead of reading as clean folder blocks. Only
// showing the *current* view's direct children (kMaxDepth = 1: nothing below the
// top level ever auto-subdivides, no matter how large) is what actually reads as
// "folders as blocks" -- double-clicking any block still re-roots the view on it for
// that folder's own full breakdown, so no detail is lost, just not shown all at once.
constexpr int kMaxDepth = 1;
constexpr qreal kMinRectToRecurse = 55.0;
constexpr qreal kMinRectToLabel = 32.0;

} // namespace

TreemapWidget::TreemapWidget(QWidget* parent) : QWidget(parent) {
    setMouseTracking(true);
    setMinimumHeight(120);
}

void TreemapWidget::setRoot(std::shared_ptr<DiskUsageNode> root) {
    m_root = std::move(root);
    m_currentView = m_root;
    m_backStack.clear();
    m_hovered.reset();
    m_selected.reset();
    update();
    emit viewChanged(m_currentView);
}

void TreemapWidget::updateRoot(std::shared_ptr<DiskUsageNode> root) {
    m_root = std::move(root);
    if (m_backStack.isEmpty()) {
        // Not drilled into anything yet -- safe to just show the fresher data in place.
        m_currentView = m_root;
        update();
        emit viewChanged(m_currentView);
    }
    // Already drilled down: leave m_currentView/m_backStack exactly as they are. They
    // still point at real (just no-longer-"live") nodes from the previous snapshot, so
    // nothing breaks -- the view simply won't reflect further scan progress until either
    // the user backs out to the root or the final setRoot() lands once scanning finishes.
}

void TreemapWidget::drillInto(std::shared_ptr<DiskUsageNode> node) {
    if (!node || !node->isDir || node->children.isEmpty())
        return;
    if (node.get() == m_currentView.get())
        return;
    m_backStack.push_back(m_currentView);
    m_currentView = node;
    m_hovered.reset();
    m_selected.reset();
    update();
    emit viewChanged(m_currentView);
}

void TreemapWidget::goBack() {
    if (m_backStack.isEmpty())
        return;
    m_currentView = m_backStack.takeLast();
    m_hovered.reset();
    m_selected.reset();
    update();
    emit viewChanged(m_currentView);
}

void TreemapWidget::goToRoot() {
    if (!m_root || m_currentView.get() == m_root.get())
        return;
    m_backStack.clear();
    m_currentView = m_root;
    m_hovered.reset();
    m_selected.reset();
    update();
    emit viewChanged(m_currentView);
}

void TreemapWidget::setSelected(std::shared_ptr<DiskUsageNode> node) {
    if (!node)
        return;

    DiskUsageNode* targetParent = node->parent;
    if (targetParent && m_currentView.get() != targetParent) {
        // drillInto() only knows how to descend one level from whatever's currently shown,
        // so walk the ancestor chain from the root back down to targetParent, one hop at a
        // time, matching each step against m_currentView's children by pointer identity.
        QVector<DiskUsageNode*> chain;
        for (DiskUsageNode* n = targetParent; n; n = n->parent)
            chain.prepend(n);

        m_backStack.clear();
        m_currentView = m_root;
        for (DiskUsageNode* step : chain) {
            if (step == m_currentView.get())
                continue;
            std::shared_ptr<DiskUsageNode> match;
            for (const auto& child : m_currentView->children) {
                if (child.get() == step) {
                    match = child;
                    break;
                }
            }
            if (!match)
                break; // `node` isn't reachable from m_root (stale snapshot) -- show what we can
            m_backStack.push_back(m_currentView);
            m_currentView = match;
        }
    }

    m_hovered.reset();
    m_selected = std::move(node);
    update();
    emit viewChanged(m_currentView);
}

void TreemapWidget::layoutAndPaint(QPainter& painter, const std::shared_ptr<DiskUsageNode>& node, const QRectF& rect,
                                    int depth) {
    if (rect.width() < 1 || rect.height() < 1)
        return;

    const bool stopHere =
        !node->isDir || node->children.isEmpty() || depth >= kMaxDepth || rect.width() < kMinRectToRecurse
        || rect.height() < kMinRectToRecurse;

    if (stopHere) {
        const FileCategory category = categorizeEntry(node->name, node->isDir);
        const QColor base = treemapCategoryColor(category);
        const bool isHovered = m_hovered && m_hovered.get() == node.get();
        const bool isSelected = m_selected && m_selected.get() == node.get();

        // A simple diagonal highlight (lighter near the top-left corner) instead of a
        // flat fill -- gives the rectangles a bit of the "cushion" depth cue classic
        // treemaps use to make adjacent same-colored areas easier to tell apart, without
        // needing a full raster cushion-shading pass.
        QLinearGradient gradient(rect.topLeft(), rect.bottomRight());
        gradient.setColorAt(0.0, base.lighter(isHovered ? 160 : 130));
        gradient.setColorAt(1.0, base.darker(isHovered ? 105 : 115));
        painter.fillRect(rect, gradient);
        // Selection is a persistent, thicker outline (distinct from the transient hover
        // lightening above) so it stays visible after the mouse moves away -- what the
        // tree widget's own selection syncs against.
        painter.setPen(QPen(isSelected ? QColor(255, 220, 80) : QColor(0, 0, 0, 90), isSelected ? 2 : 1));
        painter.drawRect(QRectF(rect).adjusted(0, 0, -1, -1));

        if (rect.width() >= kMinRectToLabel && rect.height() >= 14) {
            painter.setPen(Qt::white);
            const QRectF textRect = rect.adjusted(3, 1, -3, -1);
            const QString elided = painter.fontMetrics().elidedText(node->name, Qt::ElideRight,
                                                                      static_cast<int>(textRect.width()));
            painter.drawText(textRect, Qt::AlignLeft | Qt::AlignTop, elided);
        }

        m_layoutCache.push_back({ rect, node });
        return;
    }

    QRectF inner = rect;
    if (depth > 0) {
        // Nested folder: draw it as a subtly darker container so it visually holds its
        // own children, then squarify those children inside a 1px-inset area.
        painter.fillRect(rect, treemapCategoryColor(FileCategory::Directory).darker(180));
        painter.setPen(QColor(0, 0, 0, 130));
        painter.drawRect(QRectF(rect).adjusted(0, 0, -1, -1));
        inner = rect.adjusted(2, 2, -2, -2);
        if (inner.width() < 1 || inner.height() < 1)
            return;
    }

    QVector<qreal> sizes;
    QVector<std::shared_ptr<DiskUsageNode>> visibleChildren;
    sizes.reserve(node->children.size());
    visibleChildren.reserve(node->children.size());
    for (const auto& child : node->children) {
        if (child->sizeBytes <= 0)
            continue;
        sizes.push_back(static_cast<qreal>(child->sizeBytes));
        visibleChildren.push_back(child);
    }
    if (sizes.isEmpty())
        return;

    const qreal total = std::accumulate(sizes.begin(), sizes.end(), qreal(0));
    const qreal rectArea = inner.width() * inner.height();
    const qreal scale = total > 0 ? rectArea / total : 0;
    QVector<qreal> scaledAreas;
    scaledAreas.reserve(sizes.size());
    for (qreal s : sizes)
        scaledAreas.push_back(s * scale);

    const QVector<QRectF> childRects = squarify(scaledAreas, inner);
    for (int i = 0; i < childRects.size() && i < visibleChildren.size(); ++i)
        layoutAndPaint(painter, visibleChildren[i], childRects[i], depth + 1);
}

void TreemapWidget::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.fillRect(rect(), QColor(24, 24, 28));

    if (!m_currentView || m_currentView->children.isEmpty()) {
        painter.setPen(QColor(150, 150, 150));
        painter.drawText(rect(), Qt::AlignCenter,
                          m_currentView ? tr("Esta carpeta no tiene contenido que mostrar.")
                                        : tr("Analiza una carpeta para ver el mapa de espacio."));
        return;
    }

    m_layoutCache.clear();
    layoutAndPaint(painter, m_currentView, QRectF(rect()).adjusted(1, 1, -1, -1), 0);
}

std::shared_ptr<DiskUsageNode> TreemapWidget::nodeAt(const QPoint& pos) const {
    for (const LaidOutRect& entry : m_layoutCache) {
        if (entry.rect.contains(pos))
            return entry.node;
    }
    return nullptr;
}

void TreemapWidget::mouseMoveEvent(QMouseEvent* event) {
    const auto node = nodeAt(event->pos());
    if (node.get() != m_hovered.get()) {
        m_hovered = node;
        update();
    }
    if (node) {
        const QString sizeText = QLocale().formattedDataSize(node->sizeBytes);
        const QString detail = node->isDir ? tr("%1\n%2 -- %3 archivo(s)").arg(node->name, sizeText).arg(node->fileCount)
                                            : tr("%1\n%2").arg(node->name, sizeText);
        QToolTip::showText(event->globalPos(), detail, this);
    } else {
        QToolTip::hideText();
    }
    QWidget::mouseMoveEvent(event);
}

void TreemapWidget::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        const auto node = nodeAt(event->pos());
        if (node && node.get() != (m_selected ? m_selected.get() : nullptr)) {
            m_selected = node;
            update();
            emit nodeSelected(node);
        }
    }
    QWidget::mousePressEvent(event);
}

void TreemapWidget::mouseDoubleClickEvent(QMouseEvent* event) {
    const auto node = nodeAt(event->pos());
    if (node) {
        if (node->isDir) {
            // A folder with contents: double-click explores it (gives it the full
            // canvas). An empty folder has nothing to explore, so treat it the same as a
            // file -- "take me to this location" instead.
            if (!node->children.isEmpty())
                drillInto(node);
            else
                emit directoryActivated(node->absolutePath);
        } else {
            emit fileActivated(node->absolutePath);
        }
    }
    QWidget::mouseDoubleClickEvent(event);
}

void TreemapWidget::contextMenuEvent(QContextMenuEvent* event) {
    const auto node = nodeAt(event->pos());
    if (node)
        emit contextMenuRequestedFor(node, event->globalPos());
}

void TreemapWidget::leaveEvent(QEvent* event) {
    if (m_hovered) {
        m_hovered.reset();
        update();
    }
    QToolTip::hideText();
    QWidget::leaveEvent(event);
}

} // namespace rc::ui
