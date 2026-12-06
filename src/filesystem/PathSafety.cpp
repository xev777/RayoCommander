// SPDX-License-Identifier: GPL-3.0-or-later
#include "filesystem/PathSafety.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QSet>
#include <QStandardPaths>

namespace rc::filesystem {

namespace {

QString tr(const char* text) {
    return QCoreApplication::translate("rc::filesystem::PathSafety", text);
}

#ifdef Q_OS_WIN
constexpr Qt::CaseSensitivity kPathCase = Qt::CaseInsensitive;
#else
constexpr Qt::CaseSensitivity kPathCase = Qt::CaseSensitive;
#endif

/// Normalised for comparison: forward slashes, no trailing slash (except a bare root), cleaned of "..".
QString normalized(const QString& path) {
    QString p = QDir::cleanPath(QDir::fromNativeSeparators(path));
    while (p.size() > 1 && p.endsWith(QLatin1Char('/')) && !(p.size() == 3 && p.at(1) == QLatin1Char(':')))
        p.chop(1);
    return p;
}

QStringList systemFolders() {
    QStringList folders;
#ifdef Q_OS_WIN
    for (const char* var : { "SystemRoot", "ProgramFiles", "ProgramFiles(x86)", "ProgramW6432", "ProgramData" }) {
        const QString value = qEnvironmentVariable(var);
        if (!value.isEmpty())
            folders << normalized(value);
    }
    const QString drive = qEnvironmentVariable("SystemDrive", QStringLiteral("C:"));
    folders << normalized(drive + QStringLiteral("/Users")) << normalized(drive + QStringLiteral("/Windows/System32"))
            << normalized(drive + QStringLiteral("/$Recycle.Bin")) << normalized(drive + QStringLiteral("/Recovery"))
            << normalized(drive + QStringLiteral("/System Volume Information"));
#else
    for (const char* f : { "/bin", "/boot", "/dev", "/etc", "/lib", "/lib64", "/opt", "/proc", "/root", "/run", "/sbin", "/sys",
                           "/usr", "/var", "/home", "/Users", "/System", "/Library", "/Applications" })
        folders << QString::fromLatin1(f);
#endif
    folders.removeDuplicates();
    return folders;
}

} // namespace

QString invalidNameReason(const QString& name) {
    if (name.trimmed().isEmpty())
        return tr("El nombre no puede estar vacío.");
    if (name.size() > 255)
        return tr("El nombre es demasiado largo (máximo 255 caracteres).");
    if (name == QLatin1String(".") || name == QLatin1String(".."))
        return tr("\".\" y \"..\" no son nombres válidos.");
    if (name.contains(QLatin1Char('/')) || name.contains(QChar(0)))
        return tr("El nombre no puede contener \"/\".");

#ifdef Q_OS_WIN
    static const QString forbidden = QStringLiteral("<>:\"\\|?*");
    for (const QChar c : name) {
        if (c.unicode() < 0x20)
            return tr("El nombre contiene caracteres de control no permitidos.");
        if (forbidden.contains(c))
            return tr("El nombre no puede contener ninguno de estos caracteres: < > : \" / \\ | ? *");
    }
    if (name.endsWith(QLatin1Char(' ')) || name.endsWith(QLatin1Char('.')))
        return tr("Windows no admite nombres que terminen en espacio o en punto.");
    static const QSet<QString> reserved = [] {
        QSet<QString> set = { QStringLiteral("con"), QStringLiteral("prn"), QStringLiteral("aux"), QStringLiteral("nul") };
        for (int i = 1; i <= 9; ++i) {
            set.insert(QStringLiteral("com%1").arg(i));
            set.insert(QStringLiteral("lpt%1").arg(i));
        }
        return set;
    }();
    const QString stem = name.left(name.indexOf(QLatin1Char('.')) < 0 ? name.size() : name.indexOf(QLatin1Char('.'))).trimmed().toLower();
    if (reserved.contains(stem))
        return tr("\"%1\" es un nombre reservado de Windows (dispositivo del sistema); elige otro.").arg(stem.toUpper());
#endif
    return {};
}

QString invalidRelativePathReason(const QString& path) {
    const QStringList segments = QDir::fromNativeSeparators(path).split(QLatin1Char('/'), Qt::SkipEmptyParts);
    if (segments.isEmpty())
        return tr("El nombre no puede estar vacío.");
    for (const QString& segment : segments) {
        const QString reason = invalidNameReason(segment);
        if (!reason.isEmpty())
            return reason;
    }
    return {};
}

QString protectedPathReason(const QString& path) {
    const QString p = normalized(path);
    if (p.isEmpty())
        return {};

    const bool isRoot = p == QLatin1String("/") || (p.size() == 3 && p.at(1) == QLatin1Char(':') && p.at(2) == QLatin1Char('/'))
                        || (p.size() == 2 && p.at(1) == QLatin1Char(':'));
    if (isRoot)
        return tr("Es una unidad completa: no se puede borrar, mover ni renombrar desde aquí.");

    for (const QString& folder : systemFolders()) {
        if (p.compare(folder, kPathCase) == 0)
            return tr("Es una carpeta del sistema: borrarla, moverla o renombrarla dejaría Windows o tus programas inutilizables.");
    }
    const QString home = normalized(QStandardPaths::writableLocation(QStandardPaths::HomeLocation));
    if (!home.isEmpty() && p.compare(home, kPathCase) == 0)
        return tr("Es tu carpeta de usuario completa (contiene tus documentos, configuración y programas): no se puede borrar, mover ni renombrar.");
    return {};
}

#ifdef Q_OS_WIN
std::wstring windowsCmdExe() {
    const QString root = qEnvironmentVariable("SystemRoot", QStringLiteral("C:\Windows"));
    return QDir::toNativeSeparators(QDir(root).filePath(QStringLiteral("System32/cmd.exe"))).toStdWString();
}
#endif

bool isInsideSystemArea(const QString& path) {
    const QString p = normalized(path);
    for (const QString& folder : systemFolders()) {
        if (isSameOrInside(p, folder))
            return true;
    }
    return false;
}

bool isSameOrInside(const QString& candidate, const QString& folder) {
    const QString c = normalized(candidate);
    const QString f = normalized(folder);
    if (c.isEmpty() || f.isEmpty())
        return false;
    if (c.compare(f, kPathCase) == 0)
        return true;
    const QString prefix = f.endsWith(QLatin1Char('/')) ? f : f + QLatin1Char('/');
    return c.startsWith(prefix, kPathCase);
}

} // namespace rc::filesystem
