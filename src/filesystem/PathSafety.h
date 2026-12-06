// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>
#include <string>

namespace rc::filesystem {

/// Guards against the ordinary human slips that destroy data or make a mess, kept separate from the UI
/// so they can be tested: invalid names, operating on system folders, copying a folder into itself.

/// Empty string when `name` is fine as a single file/folder name; otherwise a clear Spanish reason.
/// Windows rules (the strictest): no `< > : " / \ | ? *`, no control characters, no trailing space or
/// dot, no reserved device names (CON, PRN, AUX, NUL, COM1-9, LPT1-9, with or without extension),
/// at most 255 characters. Elsewhere only `/`, NUL and empty/over-long names are refused.
QString invalidNameReason(const QString& name);

/// Same check for a possibly nested relative path ("a/b/c"): every segment must be valid.
QString invalidRelativePathReason(const QString& path);

/// Non-empty when `path` is something that must never be deleted, moved or renamed: a whole drive
/// ("C:/"), the Windows folder, System32, Program Files, ProgramData, the Users folder, the user's own
/// profile folder (or "/", "/usr", "/etc", ... on Linux/macOS).
QString protectedPathReason(const QString& path);

/// True for anything *inside* the operating system / installed-programs area (Windows, Program Files...).
/// Not forbidden, but worth an extra warning before deleting there.
bool isInsideSystemArea(const QString& path);

#ifdef Q_OS_WIN
/// Full path of cmd.exe (%SystemRoot%\System32\cmd.exe), so it is never looked up through the folder the user is in.
std::wstring windowsCmdExe();
#endif

/// True when `candidate` is `folder` itself or lies anywhere below it (case-insensitive on Windows).
/// Used to refuse copying/moving a folder into itself, which would recurse until the disk is full.
bool isSameOrInside(const QString& candidate, const QString& folder);

} // namespace rc::filesystem
