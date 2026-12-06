// SPDX-License-Identifier: GPL-3.0-or-later
#include "filesystem/EmptyFolders.h"

#include <QDir>
#include <QFileInfo>

namespace rc::filesystem {

namespace {

constexpr int kMaxDepth = 256; // far deeper than Windows paths allow; stops runaway recursion

/// True when the whole tree under `dir` has no files. Outermost empty subfolders of a NON-empty `dir`
/// are appended to `out` (an empty `dir` is reported by its own parent instead).
bool scan(const QString& dir, QStringList& out, const std::atomic<bool>& cancel, int depth) {
    if (cancel.load(std::memory_order_relaxed) || depth > kMaxDepth)
        return false; // when in doubt, treat as content: nothing gets offered for deletion
    // A folder we cannot read lists as empty; that must never be mistaken for "no files".
    if (!QFileInfo(dir).isReadable())
        return false;
    const QFileInfoList entries = QDir(dir).entryInfoList(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot);
    bool hasContent = false;
    QStringList emptyChildren;
    for (const QFileInfo& entry : entries) {
        if (entry.isSymLink() || entry.isJunction() || !entry.isDir()) {
            hasContent = true;
            continue;
        }
        if (scan(entry.absoluteFilePath(), out, cancel, depth + 1))
            emptyChildren.append(entry.absoluteFilePath());
        else
            hasContent = true;
    }
    if (hasContent)
        out += emptyChildren;
    return !hasContent;
}

} // namespace

QStringList findEmptyFolders(const QString& root, const std::atomic<bool>& cancel) {
    QStringList out;
    const bool rootEmpty = scan(root, out, cancel, 0);
    if (rootEmpty) {
        // The root is empty in its entirety: report its (empty) children, never the root itself.
        const QFileInfoList children = QDir(root).entryInfoList(QDir::Dirs | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot);
        for (const QFileInfo& child : children)
            out.append(child.absoluteFilePath());
    }
    return cancel.load() ? QStringList() : out;
}

bool holdsNoFiles(const QString& dir) {
    QStringList ignored;
    const std::atomic<bool> never{false};
    return scan(dir, ignored, never, 0);
}

} // namespace rc::filesystem
