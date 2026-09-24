// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "filesystem/DiskUsageScanner.h"

#include <QColor>
#include <QWidget>

#include <memory>

class QPainter;

namespace rc::ui {

/// Broad categories used to color treemap rectangles (and the legend next to them) --
/// grouped by extension rather than assigning one color per extension, since a folder
/// full of dozens of distinct extensions would otherwise turn into visual noise.
enum class FileCategory { Directory, Image, Video, Audio, Document, Archive, Code, Executable, Other };

FileCategory categorizeEntry(const QString& name, bool isDir);
QColor treemapCategoryColor(FileCategory category);
QString treemapCategoryLabel(FileCategory category);
const QVector<FileCategory>& treemapAllCategories();

/// Proportional-area "visual disk space map": a squarified treemap (Bruls/Huizing/van
/// Wijk's algorithm -- a generic, well-known layout technique, not anything specific to
/// any particular disk-usage tool) rendered and colored from scratch for RayoCommander.
/// Each rectangle's area is proportional to its file/folder's size; folders nest their
/// own children recursively (down to a depth/size cutoff, purely to keep rendering fast
/// on huge trees) so the whole picture reads at a glance, the way the reference
/// screenshot the user shared does -- but the layout math, coloring rules and drill-down
/// interaction here are an independent implementation, not a copy of any other tool's
/// code or exact visual design.
class TreemapWidget : public QWidget {
    Q_OBJECT
public:
    explicit TreemapWidget(QWidget* parent = nullptr);

    /// Replaces the whole tree and resets the drill-down view to its root.
    void setRoot(std::shared_ptr<filesystem::DiskUsageNode> root);

    /// Replaces the whole tree like setRoot(), but -- unlike it -- leaves the current
    /// drill-down view alone if the user has already navigated somewhere: used for the
    /// periodic snapshots DiskUsageScanner emits while a scan is still running, so a live
    /// update never yanks the view back to the root out from under someone mid-explore.
    /// Once scanning finishes, the dialog calls plain setRoot() with the final tree anyway.
    void updateRoot(std::shared_ptr<filesystem::DiskUsageNode> root);

    /// The directory currently being displayed (root, or a folder drilled into).
    std::shared_ptr<filesystem::DiskUsageNode> currentView() const { return m_currentView; }
    /// True once the view has been drilled into at least one level deep (covers both the
    /// "back" and "up" actions -- every drill-down, however it was triggered, pushes onto
    /// the same back-stack, so popping it always returns to the immediate parent view).
    bool canGoBack() const { return !m_backStack.isEmpty(); }

public slots:
    void drillInto(std::shared_ptr<filesystem::DiskUsageNode> node);
    void goBack();
    void goToRoot();

    /// Persistently highlights `node` (distinct from the transient hover highlight) and,
    /// if it isn't one of the current view's direct children, drills down so it becomes
    /// visible -- the treemap side of syncing selection with DiskUsageDialog's tree widget.
    void setSelected(std::shared_ptr<filesystem::DiskUsageNode> node);

signals:
    /// An empty directory rectangle was double-clicked (nothing to drill into, so this is
    /// the "go to this folder" signal instead).
    void directoryActivated(const QString& absolutePath);
    /// A file rectangle was double-clicked: "show me where this is."
    void fileActivated(const QString& absolutePath);
    /// A rectangle was single-clicked -- the tree-widget side of the selection sync.
    void nodeSelected(std::shared_ptr<filesystem::DiskUsageNode> node);
    void viewChanged(std::shared_ptr<filesystem::DiskUsageNode> node);
    void contextMenuRequestedFor(std::shared_ptr<filesystem::DiskUsageNode> node, const QPoint& globalPos);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    struct LaidOutRect {
        QRectF rect;
        std::shared_ptr<filesystem::DiskUsageNode> node;
    };

    void layoutAndPaint(QPainter& painter, const std::shared_ptr<filesystem::DiskUsageNode>& node, const QRectF& rect,
                         int depth);
    std::shared_ptr<filesystem::DiskUsageNode> nodeAt(const QPoint& pos) const;

    std::shared_ptr<filesystem::DiskUsageNode> m_root;
    std::shared_ptr<filesystem::DiskUsageNode> m_currentView;
    QVector<std::shared_ptr<filesystem::DiskUsageNode>> m_backStack;

    QVector<LaidOutRect> m_layoutCache; // leaf-level rects only, for hit-testing/tooltips
    std::shared_ptr<filesystem::DiskUsageNode> m_hovered;
    std::shared_ptr<filesystem::DiskUsageNode> m_selected;
};

} // namespace rc::ui
