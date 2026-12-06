// SPDX-License-Identifier: GPL-3.0-or-later
#include "operations/RemoteCommand.h"

#include <QRegularExpression>
#include <QUrl>

namespace rc::operations {

namespace {

bool hasControlChars(const QString& s) {
    for (const QChar c : s) {
        if (c.unicode() < 0x20 || c.unicode() == 0x7f)
            return true;
    }
    return false;
}

/// Quotes for a curl config-file value: backslash and double quote are escaped. Callers
/// have already rejected control characters (newline would end the directive).
QString q(const QString& value) {
    QString out = value;
    out.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
    out.replace(QLatin1Char('"'), QStringLiteral("\\\""));
    return QLatin1Char('"') + out + QLatin1Char('"');
}

QString schemeOf(RemoteProtocol p) {
    switch (p) {
    case RemoteProtocol::Ftp:
        return QStringLiteral("ftp");
    case RemoteProtocol::Ftps:
        return QStringLiteral("ftp"); // explicit TLS: still ftp://, upgraded via ssl-reqd
    case RemoteProtocol::Sftp:
        return QStringLiteral("sftp");
    }
    return {};
}

QByteArray commonConfig(RemoteProtocol protocol, const QString& url, const QString& user, const QString& password) {
    QString cfg;
    // speed-limit/speed-time: abort a transfer that stalls (<1 B/s for 30 s) instead of hanging.
    cfg += QStringLiteral("silent\nshow-error\nfail\nconnect-timeout = 20\nspeed-limit = 1\nspeed-time = 30\n");
    cfg += QStringLiteral("url = %1\n").arg(q(url));
    cfg += QStringLiteral("proto = \"=ftp\"\n"); // never follow a redirect or switch to another protocol
    if (!user.isEmpty())
        cfg += QStringLiteral("user = %1\n").arg(q(user + QLatin1Char(':') + password));
    else
        cfg += QStringLiteral("user = %1\n").arg(q(QStringLiteral("anonymous:anonymous@")));
    if (protocol == RemoteProtocol::Ftps)
        cfg += QStringLiteral("ssl-reqd\n"); // refuse to fall back to plaintext
    return cfg.toUtf8();
}

} // namespace

int defaultPort(RemoteProtocol protocol) {
    return protocol == RemoteProtocol::Sftp ? 22 : 21;
}

bool isValidHost(const QString& host) {
    static const QRegularExpression re(QStringLiteral("^[A-Za-z0-9][A-Za-z0-9.:-]*$"));
    return !host.isEmpty() && host.size() <= 253 && re.match(host).hasMatch();
}

bool isValidUser(const QString& user) {
    if (user.isEmpty() || user.size() > 128 || user.startsWith(QLatin1Char('-')) || hasControlChars(user))
        return false;
    return !user.contains(QLatin1Char(':')) && !user.contains(QLatin1Char('@')) && !user.contains(QLatin1Char(' '));
}

std::optional<QString> buildUrl(const RemoteTarget& target, const QString& remotePath) {
    if (!isValidHost(target.host) || target.port < 0 || target.port > 65535 || hasControlChars(remotePath))
        return std::nullopt;
    const int port = target.port ? target.port : defaultPort(target.protocol);
    QString path = remotePath;
    if (!path.startsWith(QLatin1Char('/')))
        path.prepend(QLatin1Char('/'));
    const QString encoded = QString::fromLatin1(QUrl::toPercentEncoding(path, "/"));
    const QString host = target.host.contains(QLatin1Char(':')) ? QStringLiteral("[%1]").arg(target.host) : target.host;
    return QStringLiteral("%1://%2:%3%4").arg(schemeOf(target.protocol), host).arg(port).arg(encoded);
}

std::optional<QByteArray> buildCurlConfig(RemoteProtocol protocol, const QString& url, const QString& user,
                                          const QString& password, const QString& localFile, bool upload) {
    if (hasControlChars(url) || hasControlChars(user) || hasControlChars(password) || hasControlChars(localFile)
        || (!user.isEmpty() && !isValidUser(user)))
        return std::nullopt;
    QByteArray cfg = commonConfig(protocol, url, user, password);
    if (upload)
        cfg += QStringLiteral("upload-file = %1\nftp-create-dirs\n").arg(q(localFile)).toUtf8();
    else
        cfg += QStringLiteral("output = %1\n").arg(q(localFile)).toUtf8();
    return cfg;
}

std::optional<QByteArray> buildCurlListConfig(RemoteProtocol protocol, const QString& url, const QString& user,
                                              const QString& password) {
    if (hasControlChars(url) || hasControlChars(user) || hasControlChars(password)
        || (!user.isEmpty() && !isValidUser(user)))
        return std::nullopt;
    return commonConfig(protocol, url, user, password) + QByteArray("list-only\n");
}

std::optional<QStringList> buildScpArguments(const RemoteTarget& target, const QString& remotePath,
                                             const QString& localFile, bool upload) {
    if (!isValidHost(target.host) || !isValidUser(target.user) || target.port < 0 || target.port > 65535
        || hasControlChars(remotePath) || hasControlChars(localFile) || remotePath.isEmpty())
        return std::nullopt;
    const int port = target.port ? target.port : 22;
    const QString host = target.host.contains(QLatin1Char(':')) ? QStringLiteral("[%1]").arg(target.host) : target.host;
    const QString remote = QStringLiteral("%1@%2:%3").arg(target.user, host, remotePath);
    // "-s" forces the SFTP protocol: the legacy scp protocol (OpenSSH < 9) lets a hostile server write other files
    // into the destination folder (CVE-2019-6111).
    QStringList args = { QStringLiteral("-B"), QStringLiteral("-s"),
                         QStringLiteral("-o"), QStringLiteral("BatchMode=yes"),
                         QStringLiteral("-o"), QStringLiteral("StrictHostKeyChecking=accept-new"),
                         QStringLiteral("-o"), QStringLiteral("ConnectTimeout=20"),
                         QStringLiteral("-P"), QString::number(port),
                         QStringLiteral("--") };
    if (upload)
        args << localFile << remote;
    else
        args << remote << localFile;
    return args;
}

} // namespace rc::operations
