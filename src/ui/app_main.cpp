// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/HelpContent.h"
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
#include <csignal>
#include <dbghelp.h>
#pragma comment(lib, "dbghelp.lib")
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
/// Writes the call stack (function names when a .pdb sits next to the exe) to the log.
void logStackTrace(const QString& heading) {
    appendLog(heading);
    HANDLE process = GetCurrentProcess();
    SymSetOptions(SYMOPT_LOAD_LINES | SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
    SymInitialize(process, nullptr, TRUE);
    void* frames[48];
    const USHORT count = CaptureStackBackTrace(0, 48, frames, nullptr);
    alignas(SYMBOL_INFO) char buffer[sizeof(SYMBOL_INFO) + 256] = {};
    auto* symbol = reinterpret_cast<SYMBOL_INFO*>(buffer);
    symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
    symbol->MaxNameLen = 255;
    for (USHORT i = 0; i < count; ++i) {
        const DWORD64 address = reinterpret_cast<DWORD64>(frames[i]);
        DWORD64 displacement = 0;
        const bool ok = SymFromAddr(process, address, &displacement, symbol);
        appendLog(QStringLiteral("    #%1 %2").arg(i).arg(ok ? QString::fromLatin1(symbol->Name) : QStringLiteral("0x%1").arg(address, 0, 16)));
    }
}

void abortHandler(int) {
    logStackTrace(QStringLiteral("[CRASH] abort() llamado; pila:"));
    _exit(3);
}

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
#if defined(Q_OS_WIN) && defined(NDEBUG)
    // DLL planting: by default Windows may resolve a DLL by name from the *current directory* -- e.g. the
    // Downloads folder the program was launched from, where an attacker can drop a look-alike. Restrict
    // runtime DLL loading to the application folder and System32. (Release only: development builds find
    // Qt through PATH, which this would also exclude.)
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_APPLICATION_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
    SetDllDirectoryW(L"");
#endif
    qInstallMessageHandler(messageHandler);
#ifdef Q_OS_WIN
    SetUnhandledExceptionFilter(unhandledExceptionFilter);
    std::signal(SIGABRT, abortHandler);
#ifdef _DEBUG
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT); // no modal "Debug Error!" box: log and exit
#endif
#endif
    QApplication app(argc, argv);

    // `RayoCommander --export-guide guia.html`: writes the same help the F1 window shows as a web page
    // (docs/guia.html is produced this way, so the app and the docs never diverge).
    if (app.arguments().size() == 3 && app.arguments().at(1) == QLatin1String("--export-guide")) {
        QFile out(app.arguments().at(2));
        if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate))
            return 1;
        out.write("<!doctype html><html lang=\"es\"><head><meta charset=\"utf-8\"><title>RayoCommander - Guia</title>"
                  "<style>body{font-family:Segoe UI,sans-serif;max-width:860px;margin:2em auto;padding:0 1em;line-height:1.5}"
                  "code{background:#eee;padding:0 3px}td{padding:2px 10px 2px 0}</style></head><body>");
        out.write(rc::ui::helpGuideHtml().toUtf8());
        out.write("</body></html>");
        return 0;
    }
    QApplication::setApplicationName(QStringLiteral("RayoCommander"));
    QApplication::setOrganizationName(QStringLiteral("RayoCommander"));
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/icons/app.png")));
    // Fusion draws every dialog/button/menu the same flat, modern way on every platform,
    // instead of whatever native style happens to be installed -- makes the "Claro"
    // theme actually read as one cohesive, stylized skin rather than custom-painted
    // panels sitting inside mismatched native OS dialogs.
    if (QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion")))
        QApplication::setStyle(fusion);

    QElapsedTimer startup;
    startup.start();
    rc::ui::MainWindow window;
    appendLog(QStringLiteral("[ARRANQUE] ventana construida en %1 ms").arg(startup.elapsed()));

    // The first show() of the main window (style/polish, layout, first paint of both panels) blocks for
    // ~300 ms. It used to happen the instant the splash closed, as a visible freeze right when the user
    // starts working. Now the window is shown *invisibly* (opacity 0) while the splash is already on
    // screen, so that cost is paid under the splash; when the splash ends it is just faded in.
    auto* splash = new rc::ui::SplashWindow();
    splash->showThenClose([&window, &startup]() {
        window.setWindowOpacity(1.0);
        window.raise();
        window.activateWindow();
        appendLog(QStringLiteral("[ARRANQUE] ventana visible a los %1 ms").arg(startup.elapsed()));
    });
    QApplication::processEvents(); // let the splash paint before the expensive first show()
    QElapsedTimer showTimer;
    showTimer.start();
    window.setWindowOpacity(0.0);
    window.show();
    appendLog(QStringLiteral("[ARRANQUE] primer show() (oculto bajo el splash): %1 ms").arg(showTimer.elapsed()));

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
