// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>

namespace rc::filesystem {

/// True for a symlink (all platforms) or an NTFS junction/reparse point on Windows.
/// DirectoryListing uses this to avoid descending into it: a junction pointing at an
/// ancestor (or itself) would recurse forever, and one pointing outside the tree the
/// user actually selected would silently pull in files they never asked for.
bool isSymlinkOrJunction(const QString& absolutePath);

/// True only for a Windows system-protected file/folder (the FILE_ATTRIBUTE_SYSTEM bit
/// -- what Explorer itself calls a "system file"), always false on other platforms
/// (Unix has no equivalent concept). MainWindow::deleteSelected() refuses to send one of
/// these to the trash, and the panel colors it differently (see Theme::systemForeground).
bool isSystemProtected(const QString& absolutePath);

/// Guards ZIP extraction against "Zip slip": a malicious archive entry named e.g.
/// "../../../../Windows/System32/evil.dll" or "C:/Windows/evil.dll" that would otherwise
/// write outside the extraction folder the user chose. Rejects any entry path that's
/// absolute, or that (after resolving it against `destDir` and normalizing "." / "..")
/// doesn't stay inside `destDir`. Pure string/path logic -- no filesystem access, so it's
/// usable (and testable) before anything is actually written to disk.
bool isSafeExtractionPath(const QString& destDir, const QString& entryRelativePath);

} // namespace rc::filesystem
