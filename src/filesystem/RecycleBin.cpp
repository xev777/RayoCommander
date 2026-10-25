// SPDX-License-Identifier: GPL-3.0-or-later
#include "filesystem/RecycleBin.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

#ifdef Q_OS_WIN
#include <qt_windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <shobjidl.h>
#include <oleauto.h>

#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "shlwapi.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")
#endif

namespace rc::filesystem {

#ifdef Q_OS_WIN

namespace {

template <typename T>
struct ComPtr {
    T* p = nullptr;
    ~ComPtr() {
        if (p)
            p->Release();
    }
    T** put() { return &p; }
    T* operator->() const { return p; }
    explicit operator bool() const { return p != nullptr; }
};

// "Date deleted" of a Recycle Bin item -- {9B174B33-40FF-11D2-A27E-00C04FC30871}, pid 3.
const SHCOLUMNID kDateDeleted = { { 0x9B174B33, 0x40FF, 0x11D2, { 0xA2, 0x7E, 0x00, 0xC0, 0x4F, 0xC3, 0x08, 0x71 } }, 3 };

QString strRetToQString(STRRET& sr, PCUITEMID_CHILD pidl) {
    wchar_t buf[MAX_PATH * 2] = {};
    if (FAILED(StrRetToBufW(&sr, pidl, buf, ARRAYSIZE(buf))))
        return {};
    return QString::fromWCharArray(buf);
}

} // namespace

bool restoreFromTrash(const QString& originalPath, const QString&) {
    const QFileInfo target(originalPath);
    const QString wantedDir = QDir::toNativeSeparators(target.absolutePath());
    const QString fileName = target.fileName();
    const QString baseName = target.completeBaseName(); // the bin may hide extensions

    PIDLIST_ABSOLUTE binPidl = nullptr;
    if (FAILED(SHGetSpecialFolderLocation(nullptr, CSIDL_BITBUCKET, &binPidl)))
        return false;
    ComPtr<IShellFolder> desktop;
    ComPtr<IShellFolder2> bin;
    bool restored = false;
    if (SUCCEEDED(SHGetDesktopFolder(desktop.put()))
        && SUCCEEDED(desktop->BindToObject(binPidl, nullptr, IID_IShellFolder2, reinterpret_cast<void**>(bin.put())))) {
        ComPtr<IEnumIDList> items;
        if (SUCCEEDED(bin->EnumObjects(nullptr, SHCONTF_FOLDERS | SHCONTF_NONFOLDERS | SHCONTF_INCLUDEHIDDEN, items.put()))) {
            PITEMID_CHILD best = nullptr;
            double bestDeleted = -1.0;
            PITEMID_CHILD pidl = nullptr;
            ULONG fetched = 0;
            while (items->Next(1, &pidl, &fetched) == S_OK && fetched == 1) {
                STRRET nameRet;
                SHELLDETAILS where = {};
                bool match = false;
                if (SUCCEEDED(bin->GetDisplayNameOf(pidl, SHGDN_INFOLDER, &nameRet))
                    && SUCCEEDED(bin->GetDetailsOf(pidl, 1, &where))) {
                    const QString name = strRetToQString(nameRet, pidl);
                    const QString location = strRetToQString(where.str, pidl);
                    match = location.compare(wantedDir, Qt::CaseInsensitive) == 0
                            && (name.compare(fileName, Qt::CaseInsensitive) == 0
                                || name.compare(baseName, Qt::CaseInsensitive) == 0);
                }
                if (match) {
                    VARIANT v;
                    VariantInit(&v);
                    double deleted = 0.0;
                    if (SUCCEEDED(bin->GetDetailsEx(pidl, &kDateDeleted, &v)) && v.vt == VT_DATE)
                        deleted = v.date;
                    VariantClear(&v);
                    if (deleted >= bestDeleted) { // newest deletion wins when the name was trashed several times
                        if (best)
                            ILFree(best);
                        best = pidl;
                        bestDeleted = deleted;
                        pidl = nullptr;
                    }
                }
                if (pidl)
                    ILFree(pidl);
                pidl = nullptr;
            }
            if (best) {
                ComPtr<IContextMenu> menu;
                PCUITEMID_CHILD one = best;
                if (SUCCEEDED(bin->GetUIObjectOf(nullptr, 1, &one, IID_IContextMenu, nullptr,
                                                 reinterpret_cast<void**>(menu.put())))) {
                    HMENU hmenu = CreatePopupMenu();
                    if (SUCCEEDED(menu->QueryContextMenu(hmenu, 0, 1, 0x7FFF, CMF_NORMAL))) {
                        CMINVOKECOMMANDINFO info = {};
                        info.cbSize = sizeof(info);
                        info.lpVerb = "undelete";
                        info.nShow = SW_HIDE;
                        restored = SUCCEEDED(menu->InvokeCommand(&info));
                    }
                    DestroyMenu(hmenu);
                }
                ILFree(best);
            }
        }
    }
    ILFree(binPidl);
    return restored && QFileInfo::exists(originalPath);
}

#else

bool restoreFromTrash(const QString& originalPath, const QString& pathInTrash) {
    if (pathInTrash.isEmpty() || !QFileInfo::exists(pathInTrash) || QFileInfo::exists(originalPath))
        return false;
    QDir().mkpath(QFileInfo(originalPath).absolutePath());
    const bool ok = QFile::rename(pathInTrash, originalPath);
#ifdef Q_OS_LINUX
    if (ok) { // freedesktop trash: also drop the matching .trashinfo record
        const QFileInfo trashed(pathInTrash);
        QFile::remove(trashed.absolutePath() + QStringLiteral("/../info/") + trashed.fileName()
                      + QStringLiteral(".trashinfo"));
    }
#endif
    return ok;
}

#endif

} // namespace rc::filesystem
