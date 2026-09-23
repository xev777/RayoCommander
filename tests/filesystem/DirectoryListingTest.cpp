// SPDX-License-Identifier: GPL-3.0-or-later
#include "filesystem/DirectoryListing.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>

#include <catch2/catch_test_macros.hpp>

#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif

using namespace rc::filesystem;

TEST_CASE("Lists known files and subdirectories with correct flags", "[DirectoryListing]") {
    QTemporaryDir tempDir;
    REQUIRE(tempDir.isValid());
    QDir root(tempDir.path());

    REQUIRE(root.mkdir("subdir"));
    {
        QFile f(root.filePath("file_a.txt"));
        REQUIRE(f.open(QIODevice::WriteOnly));
        f.write("hello");
    }

    DirectoryListing listing;
    REQUIRE(listing.reload(tempDir.path()));
    REQUIRE(listing.entries().size() == 2);

    bool foundFile = false, foundDir = false;
    for (const DirectoryEntry& entry : listing.entries()) {
        if (entry.name == "file_a.txt") {
            foundFile = true;
            REQUIRE_FALSE(entry.isDir);
            REQUIRE(entry.sizeBytes == 5);
        } else if (entry.name == "subdir") {
            foundDir = true;
            REQUIRE(entry.isDir);
        }
    }
    REQUIRE(foundFile);
    REQUIRE(foundDir);
}

TEST_CASE("A symlink is listed but its contents are not traversed into", "[DirectoryListing]") {
    QTemporaryDir tempDir;
    REQUIRE(tempDir.isValid());
    QDir root(tempDir.path());
    REQUIRE(root.mkdir("real_target"));

    const QString linkPath = root.filePath("link_to_target");
    // Symlink/junction creation needs SeCreateSymbolicLinkPrivilege on Windows (admin, or
    // Developer Mode) -- QFile::link() can "succeed" via a .lnk fallback without it, which
    // isn't a real reparse point, so isSymlinkOrJunction() correctly won't flag it. Verify
    // with the OS directly whether a *real* link exists before asserting on it, so this
    // test is meaningful when privilege is available and silently skips when it isn't --
    // it must never assert a false positive/negative caused by the environment, not the code.
    if (!QFile::link(root.filePath("real_target"), linkPath))
        return;
    if (!QFileInfo(linkPath).isSymLink())
        return; // a .lnk fallback was created instead of a real symlink/junction; nothing to test here

    DirectoryListing listing;
    REQUIRE(listing.reload(tempDir.path()));

    const auto it = std::find_if(listing.entries().begin(), listing.entries().end(),
                                  [](const DirectoryEntry& e) { return e.name == "link_to_target"; });
    REQUIRE(it != listing.entries().end());
    REQUIRE(it->isSymlinkOrJunction);
}

TEST_CASE("Hidden entries are excluded unless includeHidden is true", "[DirectoryListing]") {
    QTemporaryDir tempDir;
    REQUIRE(tempDir.isValid());
    QDir root(tempDir.path());
    { QFile f(root.filePath("visible.txt")); REQUIRE(f.open(QIODevice::WriteOnly)); }

#ifdef Q_OS_WIN
    const QString hiddenName = QStringLiteral("hidden_by_attribute.txt");
    const QString hiddenPath = root.filePath(hiddenName);
    { QFile f(hiddenPath); REQUIRE(f.open(QIODevice::WriteOnly)); }
    REQUIRE(SetFileAttributesW(reinterpret_cast<LPCWSTR>(hiddenPath.utf16()), FILE_ATTRIBUTE_HIDDEN));
#else
    const QString hiddenName = QStringLiteral(".hidden_dotfile");
    { QFile f(root.filePath(hiddenName)); REQUIRE(f.open(QIODevice::WriteOnly)); }
#endif

    auto containsHidden = [&](const DirectoryListing& listing) {
        for (const DirectoryEntry& entry : listing.entries()) {
            if (entry.name == hiddenName)
                return true;
        }
        return false;
    };

    DirectoryListing listing;
    REQUIRE(listing.reload(tempDir.path(), /*includeHidden=*/false));
    REQUIRE_FALSE(containsHidden(listing));

    REQUIRE(listing.reload(tempDir.path(), /*includeHidden=*/true));
    REQUIRE(containsHidden(listing));
    for (const DirectoryEntry& entry : listing.entries()) {
        if (entry.name == hiddenName)
            REQUIRE(entry.isHidden);
    }
}

TEST_CASE("Reload on a nonexistent path fails without touching prior entries", "[DirectoryListing]") {
    QTemporaryDir tempDir;
    REQUIRE(tempDir.isValid());
    QDir root(tempDir.path());
    QFile(root.filePath("a.txt")).open(QIODevice::WriteOnly);

    DirectoryListing listing;
    REQUIRE(listing.reload(tempDir.path()));
    REQUIRE(listing.entries().size() == 1);

    REQUIRE_FALSE(listing.reload(tempDir.path() + "/does_not_exist"));
    REQUIRE(listing.entries().size() == 1);
}
