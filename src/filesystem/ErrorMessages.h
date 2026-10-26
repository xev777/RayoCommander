// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>

namespace rc::filesystem {

/// What a caller was trying to do with a path when it failed.
enum class FileAccess { Read, Write, Delete };

/// Turns the raw numeric error of the operating system into a plain-language Spanish
/// explanation that says what happened *and* what to do about it, e.g.
/// "El archivo está en uso por otro programa. Ciérralo e inténtalo de nuevo."
/// Each returns an empty string for a code it has no better wording for, so callers can fall
/// back to their own generic text.
QString explainWindowsError(unsigned long code);   // GetLastError() values
QString explainErrno(int err);                      // POSIX errno values
QString explainShellExecuteError(long code);        // ShellExecute's <= 32 return codes
QString explainCurlExit(int exitCode);              // curl's process exit codes (FTP/FTPS)
QString explainScpFailure(int exitCode, const QString& stderrText); // OpenSSH scp (SFTP)

/// Asks the OS *why* `path` can't be used as requested, and explains it. On Windows it repeats
/// the failed open with CreateFile to read the exact GetLastError() (Qt only exposes a coarse
/// error); on POSIX it re-runs open(2) for errno. Only ever called on the failure path, so the
/// extra syscall costs nothing in normal operation. Returns `fallback` when the probe finds nothing
/// wrong (the failure was transient) or has no wording for it.
QString explainFileFailure(const QString& path, FileAccess access, const QString& fallback = QString());

} // namespace rc::filesystem
