// SPDX-License-Identifier: GPL-3.0-or-later
#include "filesystem/ErrorMessages.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>

#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif

#include <catch2/catch_test_macros.hpp>

using namespace rc::filesystem;

TEST_CASE("Windows error codes are explained in plain Spanish with what to do", "[ErrorMessages]") {
    CHECK(explainWindowsError(32).contains("otro programa"));
    CHECK(explainWindowsError(5).contains("Acceso denegado"));
    CHECK(explainWindowsError(112).contains("espacio"));
    CHECK(explainWindowsError(206).contains("260"));
    CHECK(explainWindowsError(2).contains("ya no existe"));
    CHECK(explainWindowsError(53).contains("red"));
    CHECK(explainWindowsError(999999).isEmpty()); // unknown: caller keeps its own wording
}

TEST_CASE("Shell, curl and scp failures are explained", "[ErrorMessages]") {
    CHECK(explainShellExecuteError(31).contains("aplicación asociada"));
    CHECK(explainShellExecuteError(5).contains("Acceso denegado"));
    CHECK(explainCurlExit(6).contains("servidor"));
    CHECK(explainCurlExit(67).contains("contraseña"));
    CHECK(explainCurlExit(35).contains("TLS"));
    CHECK(explainCurlExit(9999).isEmpty());
    CHECK(explainScpFailure(255, "user@host: Permission denied (publickey).").contains("clave SSH"));
    CHECK(explainScpFailure(255, "ssh: Could not resolve hostname nope: Name or service not known").contains("No se encontró"));
    CHECK(explainScpFailure(1, "gibberish").isEmpty());
}

TEST_CASE("explainFileFailure diagnoses a missing source and a missing destination folder", "[ErrorMessages]") {
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    CHECK(explainFileFailure(dir.filePath("nope.txt"), FileAccess::Read, "fallback").contains("ya no existe"));
    CHECK(explainFileFailure(dir.filePath("missing-folder/new.txt"), FileAccess::Write, "fallback").contains("no existe"));
    // A healthy file has nothing to explain: the caller's own wording is returned.
    QFile f(dir.filePath("ok.txt"));
    REQUIRE(f.open(QIODevice::WriteOnly));
    f.close();
    CHECK(explainFileFailure(dir.filePath("ok.txt"), FileAccess::Read, "fallback") == "fallback");
}

#ifdef Q_OS_WIN
TEST_CASE("explainFileFailure recognises a file locked by another program", "[ErrorMessages]") {
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    const QString path = dir.filePath("locked.txt");
    { QFile f(path); REQUIRE(f.open(QIODevice::WriteOnly)); f.write("x"); }

    // Hold the file open with no sharing at all, like an editor/antivirus/another copy would.
    HANDLE h = CreateFileW(reinterpret_cast<LPCWSTR>(QDir::toNativeSeparators(path).utf16()),
                           GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    REQUIRE(h != INVALID_HANDLE_VALUE);
    const QString text = explainFileFailure(path, FileAccess::Write, "fallback");
    CloseHandle(h);
    CHECK(text.contains("otro programa"));
}
#endif
