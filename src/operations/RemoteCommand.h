// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>

#include <optional>

namespace rc::operations {

/// Pure builders for the external-tool command lines behind "copy to/from a server":
/// FTP / FTPS (explicit TLS) go through the system `curl`, SFTP through OpenSSH's `scp`.
/// Nothing here runs a process or touches the network, so the escaping/validation -- the
/// part that matters for security -- is unit-testable.
enum class RemoteProtocol { Ftp, Ftps, Sftp };

struct RemoteTarget {
    RemoteProtocol protocol = RemoteProtocol::Ftp;
    QString host;
    int port = 0; // 0 = protocol default
    QString user;
};

/// Hostnames/IPs only: letters, digits, '.', '-', ':' (IPv6) -- and never a leading '-', so a
/// host can't be mistaken for a command-line option. Users: no whitespace/control chars,
/// no ':' or '@', no leading '-'.
bool isValidHost(const QString& host);
bool isValidUser(const QString& user);

/// "ftp://host:port/path" (path percent-encoded). nullopt if host/port/path are invalid.
std::optional<QString> buildUrl(const RemoteTarget& target, const QString& remotePath);

/// A curl config-file body (fed to `curl --config -` on stdin, so the password never
/// appears in a process listing). One request: download `url` to `localFile`, or upload
/// `localFile` to `url`. nullopt if any value contains a newline/NUL (which would let a
/// value smuggle in extra config directives).
std::optional<QByteArray> buildCurlConfig(RemoteProtocol protocol, const QString& url, const QString& user,
                                          const QString& password, const QString& localFile, bool upload);

/// Same, but for a directory listing (names only) of `url`.
std::optional<QByteArray> buildCurlListConfig(RemoteProtocol protocol, const QString& url, const QString& user,
                                              const QString& password);

/// Arguments for `scp` (key/agent authentication only: BatchMode, no password prompts;
/// unknown host keys are recorded on first use, changed ones are refused).
/// nullopt on invalid host/user/port.
std::optional<QStringList> buildScpArguments(const RemoteTarget& target, const QString& remotePath,
                                             const QString& localFile, bool upload);

int defaultPort(RemoteProtocol protocol);

} // namespace rc::operations
