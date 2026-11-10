// SPDX-License-Identifier: GPL-3.0-or-later
#include "operations/UpdateCheck.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>

#ifndef RC_APP_VERSION
#define RC_APP_VERSION "0.0.0"
#endif

namespace rc::operations {

namespace {

QList<int> parts(const QString& version) {
    QString v = version.trimmed();
    if (v.startsWith(QLatin1Char('v')) || v.startsWith(QLatin1Char('V')))
        v.remove(0, 1);
    v = v.section(QLatin1Char('-'), 0, 0).section(QLatin1Char('+'), 0, 0); // drop "-beta", "+build"
    QList<int> out;
    for (const QString& piece : v.split(QLatin1Char('.')))
        out.append(piece.toInt());
    return out;
}

} // namespace

QString currentVersion() {
    return QStringLiteral(RC_APP_VERSION);
}

bool isNewerVersion(const QString& latest, const QString& current) {
    const QList<int> a = parts(latest);
    const QList<int> b = parts(current);
    const int n = qMax(a.size(), b.size());
    for (int i = 0; i < n; ++i) {
        const int x = i < a.size() ? a[i] : 0;
        const int y = i < b.size() ? b[i] : 0;
        if (x != y)
            return x > y;
    }
    return false;
}

bool isSafeReleaseUrl(const QUrl& url) {
    return url.isValid() && url.scheme() == QLatin1String("https") && url.host() == QLatin1String("github.com") &&
           url.userInfo().isEmpty();
}

std::optional<ReleaseInfo> parseLatestRelease(const QByteArray& json) {
    const QJsonDocument doc = QJsonDocument::fromJson(json);
    if (!doc.isObject())
        return std::nullopt;
    const QJsonObject obj = doc.object();
    QString tag = obj.value(QStringLiteral("tag_name")).toString().trimmed();
    if (tag.isEmpty() || tag.size() > 64)
        return std::nullopt;
    if (tag.startsWith(QLatin1Char('v')) || tag.startsWith(QLatin1Char('V')))
        tag.remove(0, 1);
    const QUrl page(obj.value(QStringLiteral("html_url")).toString());
    ReleaseInfo info;
    info.version = tag;
    info.pageUrl = isSafeReleaseUrl(page) ? page : QUrl(QStringLiteral("https://github.com/xev777/RayoCommander/releases"));
    return info;
}

QStringList latestReleaseCurlArgs() {
    return {QStringLiteral("--silent"),
            QStringLiteral("--show-error"),
            QStringLiteral("--proto"),
            QStringLiteral("=https"),
            QStringLiteral("--connect-timeout"),
            QStringLiteral("10"),
            QStringLiteral("--max-time"),
            QStringLiteral("20"),
            QStringLiteral("--max-filesize"),
            QStringLiteral("1000000"),
            QStringLiteral("-H"),
            QStringLiteral("Accept: application/vnd.github+json"),
            QStringLiteral("-H"),
            QStringLiteral("User-Agent: RayoCommander"),
            QStringLiteral("https://api.github.com/repos/xev777/RayoCommander/releases/latest")};
}

QString systemCurlPath() {
#ifdef Q_OS_WIN
    const QString sys = QDir(qEnvironmentVariable("SystemRoot", QStringLiteral("C:/Windows"))).filePath(QStringLiteral("System32/curl.exe"));
    return QFileInfo::exists(sys) ? sys : QString();
#else
    return QStandardPaths::findExecutable(QStringLiteral("curl"));
#endif
}

} // namespace rc::operations
