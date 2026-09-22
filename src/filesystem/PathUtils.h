// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>

namespace rc::filesystem {

/// True for a symlink (all platforms) or an NTFS junction/reparse point on Windows.
/// DirectoryListing uses this to avoid descending into it: a junction pointing at an
/// ancestor (or itself) would recurse forever, and one pointing outside the tree the
/// user actually selected would silently pull in files they never asked for.
bool isSymlinkOrJunction(const QString& absolutePath);

} // namespace rc::filesystem
