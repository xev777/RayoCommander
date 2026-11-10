// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>
#include <QUrl>

#include <optional>

namespace rc::operations {

/// The newest published release, as reported by GitHub's "latest release" endpoint.
struct ReleaseInfo {
    QString version; ///< without a leading "v", e.g. "1.2.0"
    QUrl pageUrl;    ///< the release page on github.com (where the installer is downloaded by hand)
};

/// This build's version (from the project() version in CMake).
QString currentVersion();

/// True when `latest` is a higher dotted version than `current` ("1.10.0" > "1.9.2"; a leading "v" is ignored).
bool isNewerVersion(const QString& latest, const QString& current);

/// Reads the JSON of GET /repos/{owner}/{repo}/releases/latest. Empty when it is not a release (404 message, junk).
std::optional<ReleaseInfo> parseLatestRelease(const QByteArray& json);

/// Only https pages on github.com are ever opened from a release answer (the JSON is untrusted data).
bool isSafeReleaseUrl(const QUrl& url);

/// Arguments for curl: https only, short timeouts, no redirects away from the API.
QStringList latestReleaseCurlArgs();

/// System curl (Windows 10/11 ships System32\curl.exe); empty when missing.
QString systemCurlPath();

} // namespace rc::operations
