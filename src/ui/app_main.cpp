// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/MainWindow.h"
#include "ui/SplashWindow.h"

#include <QApplication>
#include <QDateTime>
#include <QElapsedTimer>
#include <QTimer>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QIcon>
#include <QMutex>
#include <QStandardPaths>
#include <QStyleFactory>
#include <QStringConverter>
#include <QTextStream>

#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif

namespace {

QString logFilePath() {
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir);
    return QDir(dir).filePath(QStringLiteral("rayocommander.log"));
}

/// Appends one line to the log (best effort: logging must never itself become a failure).
/// The file is rotated to .old once it passes 1 MB so it can't grow without bound.
void appendLog(const QString& line) {
    static QMutex mutex;
    QMutexLocker lock(&mutex);
    const QString path = logFilePath();
    if (QFileInfo(path).size() > 1024 * 1024) {
        QFile::remove(path + QStringLiteral(".old"));
        QFile::rename(path, path + QStringLiteral(".old"));
    }
    QFile file(path);
    if (file.open(QIODevice::Append | QIODevice::Text)) {
        QTextStream out(&file);
        out.setEncoding(QStringConverter::Utf8); // the log is UTF-8 (accents were coming out as mojibake)
        out << QDateTime::currentDateTime().toString(Qt::ISODate) << "  " << line << '\n';
    }
}

void messageHandler(QtMsgType type, const QMessageLogContext&, const QString& message) {
    // Warnings and worse go to the log; plain debug chatter does not.
    if (type == QtDebugMsg || type == QtInfoMsg)
        return;
    const char* label = type == QtWarningMsg ? "AVISO" : (type == QtCriticalMsg ? "ERROR" : "FATAL");
    appendLog(QStringLiteral("[%1] %2").arg(QLatin1String(label), message));
}

#ifdef Q_OS_WIN
LONG WINAPI unhandledExceptionFilter(EXCEPTION_POINTERS* info) {
    // Leave a trace of *what* crashed, then let Windows' own error reporting proceed as usual.
    appendLog(QStringLiteral("[CRASH] excepcion 0x%1 en la direccion 0x%2")
                  .arg(quint32(info->ExceptionRecord->ExceptionCode), 8, 16, QLatin1Char('0'))
                  .arg(quint64(reinterpret_cast<quintptr>(info->ExceptionRecord->ExceptionAddress)), 0, 16));
    return EXCEPTION_CONTINUE_SEARCH;
}
#endif

} // namespace

int main(int argc, char* argv[]) {
    qInstallMessageHandler(messageHandler);
#ifdef Q_OS_WIN
    SetUnhandledExceptionFilter(unhandledExceptionFilter);
#endif
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("RayoCommander"));
    QApplication::setOrganizationName(QStringLiteral("RayoCommander"));
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/icons/app.png")));
    // Fusion draws every dialog/button/menu the same flat, modern way on every platform,
    // instead of whatever native style happens to be installed -- makes the "Claro"
    // theme actually read as one cohesive, stylized skin rather than custom-painted
    // panels sitting inside mismatched native OS dialogs.
    if (QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion")))
        QApplication::setStyle(fusion);

    rc::ui::MainWindow window;

    auto* splash = new rc::ui::SplashWindow();
    splash->showThenClose([&window]() { window.show(); });

    // Diagnostic: when the UI thread is blocked for a noticeable time (default 250 ms; override with the
    // RC_STALL_MS environment variable) leave a line in the log, so "it lags when I open folders" can be
    // traced to a moment instead of guessed at.
    const qint64 stallLimit = qEnvironmentVariableIntValue("RC_STALL_MS") > 0 ? qEnvironmentVariableIntValue("RC_STALL_MS") : 250;
    auto* stallClock = new QElapsedTimer;
    stallClock->start();
    auto* lastTick = new qint64(0);
    auto* stallTimer = new QTimer(&app);
    stallTimer->setInterval(20);
    QObject::connect(stallTimer, &QTimer::timeout, &app, [stallClock, lastTick, stallLimit]() {
        const qint64 now = stallClock->elapsed();
        if (*lastTick && now - *lastTick > stallLimit)
            appendLog(QStringLiteral("[LAG] la interfaz estuvo bloqueada %1 ms").arg(now - *lastTick));
        *lastTick = now;
    });
    stallTimer->start();

    appendLog(QStringLiteral("[INICIO] RayoCommander arrancó"));
    return QApplication::exec();
}
