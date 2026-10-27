// SPDX-License-Identifier: GPL-3.0-or-later
#include "filesystem/FileIndex.h"
#include "filesystem/PathUtils.h"

#include <QDataStream>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMetaObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStorageInfo>
#include <QThread>

#include <algorithm>
#include <functional>

#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif

namespace rc::filesystem {

namespace {

constexpr quint32 kMagic = 0x52434958; // "RCIX"
constexpr quint32 kVersion = 2;

bool isSkippedDirName(const QString& name) {
    // Windows bookkeeping folders: huge, not useful to search, and mostly access-denied anyway.
    return name == QLatin1String("$Recycle.Bin") || name == QLatin1String("System Volume Information");
}

/// Per-UTF-16-unit lowercase: guaranteed to keep the string length (QString::toLower() may not for
/// a few special characters), which the offsets shared by both strings rely on.
QString lowerSameLength(const QString& s) {
    QString out = s;
    for (QChar& c : out)
        c = c.toLower();
    return out;
}

} // namespace

void FileIndex::Data::finishLower() {
    lowerNames = lowerSameLength(names);
}

QString FileIndex::Data::pathOf(int entry) const {
    const int start = offsets.at(entry);
    const int end = names.indexOf(QLatin1Char('\n'), start);
    return dirs.at(dirIndex.at(entry)) + names.mid(start, end - start);
}

namespace {

/// Adds one entry (the name is appended with its '\n' terminator).
void addEntry(FileIndex::Data& d, int dirId, const QString& name) {
    d.offsets.push_back(int(d.names.size()));
    d.dirIndex.push_back(dirId);
    d.names += name;
    d.names += QLatin1Char('\n');
}

/// Walks `root` depth-first, appending every entry. Returns false if cancelled.
bool walk(const QString& root, const std::atomic<bool>& cancel, FileIndex::Data& d, const std::function<void()>& tick) {
#ifdef Q_OS_WIN
    std::function<bool(const QString&)> rec = [&](const QString& dir) -> bool {
        WIN32_FIND_DATAW fd;
        const QString pattern = QDir::toNativeSeparators(dir) + QStringLiteral("\\*");
        HANDLE h = FindFirstFileExW(reinterpret_cast<LPCWSTR>(pattern.utf16()), FindExInfoBasic, &fd,
                                    FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH);
        if (h == INVALID_HANDLE_VALUE)
            return true; // unreadable folder: skip it, keep going
        const QString prefix = dir.endsWith(QLatin1Char('/')) ? dir : dir + QLatin1Char('/');
        const int dirId = int(d.dirs.size());
        d.dirs.push_back(prefix);
        QStringList subdirs;
        do {
            if (cancel.load(std::memory_order_relaxed)) {
                FindClose(h);
                return false;
            }
            const QString name = QString::fromWCharArray(fd.cFileName);
            if (name == QLatin1String(".") || name == QLatin1String(".."))
                continue;
            addEntry(d, dirId, name);
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !isSkippedDirName(name)) {
                const bool link = (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)
                                  && (fd.dwReserved0 == IO_REPARSE_TAG_SYMLINK || fd.dwReserved0 == IO_REPARSE_TAG_MOUNT_POINT);
                if (!link)
                    subdirs << prefix + name;
            }
            if ((d.offsets.size() & 0x3FFF) == 0)
                tick();
        } while (FindNextFileW(h, &fd));
        FindClose(h);
        for (const QString& sub : subdirs) {
            if (!rec(sub))
                return false;
        }
        return true;
    };
    return rec(QDir::fromNativeSeparators(root));
#else
    std::function<bool(const QString&)> rec = [&](const QString& dir) -> bool {
        const QString prefix = dir.endsWith(QLatin1Char('/')) ? dir : dir + QLatin1Char('/');
        const int dirId = int(d.dirs.size());
        d.dirs.push_back(prefix);
        const auto infos = QDir(dir).entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System);
        QStringList subdirs;
        for (const QFileInfo& info : infos) {
            if (cancel.load(std::memory_order_relaxed))
                return false;
            addEntry(d, dirId, info.fileName());
            if (info.isDir() && !isSkippedDirName(info.fileName()) && !isSymlinkOrJunction(info.absoluteFilePath()))
                subdirs << info.absoluteFilePath();
            if ((d.offsets.size() & 0x3FFF) == 0)
                tick();
        }
        for (const QString& sub : subdirs) {
            if (!rec(sub))
                return false;
        }
        return true;
    };
    return rec(root);
#endif
}

} // namespace

FileIndex::FileIndex(QString persistPath, QObject* parent) : QObject(parent), m_persistPath(std::move(persistPath)) {
    qRegisterMetaType<QVector<rc::filesystem::SearchResult>>();
}

FileIndex::~FileIndex() {
    m_cancel = true;
    joinThread();
}

void FileIndex::joinThread() {
    if (m_thread) {
        m_thread->wait();
        m_thread.reset();
    }
}

void FileIndex::startThread(std::function<void()> work) {
    joinThread();
    // An index of millions of names needs hundreds of MB: on a machine that is short of memory the
    // allocation throws. An exception escaping a thread would call std::terminate and abort the whole
    // application, so every worker body is guarded -- a failure just leaves "no index" and is logged.
    m_thread.reset(QThread::create([this, work = std::move(work)]() {
        try {
            work();
        } catch (const std::bad_alloc&) {
            qWarning("FileIndex: sin memoria suficiente para el indice de busqueda");
            m_loadFailed = true;
            m_building = false;
            QMetaObject::invokeMethod(this, [this]() { emit ready(); }, Qt::QueuedConnection);
        } catch (const std::exception& e) {
            qWarning("FileIndex: error inesperado: %s", e.what());
            m_loadFailed = true;
            m_building = false;
            QMetaObject::invokeMethod(this, [this]() { emit ready(); }, Qt::QueuedConnection);
        } catch (...) {
            qWarning("FileIndex: error desconocido");
            m_loadFailed = true;
            m_building = false;
        }
    }));
    m_thread->start();
}

void FileIndex::ensureAvailable(const QStringList& roots) {
    if (hasData() || m_building.load())
        return;
    if (!m_loadFailed.load() && QFileInfo::exists(m_persistPath))
        loadFromDisk();
    else
        rebuild(roots);
}

bool FileIndex::hasData() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_data && !m_data->offsets.isEmpty();
}

qint64 FileIndex::entryCount() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_data ? m_data->offsets.size() : 0;
}

QDateTime FileIndex::builtAt() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_data ? m_data->builtAt : QDateTime();
}

QStringList FileIndex::roots() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_data ? m_data->roots : QStringList();
}

QStringList FileIndex::defaultRoots() {
    QStringList roots;
#ifdef Q_OS_WIN
    for (const QStorageInfo& v : QStorageInfo::mountedVolumes()) {
        if (!v.isValid() || !v.isReady())
            continue;
        const QString root = v.rootPath();
        if (GetDriveTypeW(reinterpret_cast<LPCWSTR>(QDir::toNativeSeparators(root).utf16())) == DRIVE_FIXED)
            roots << root;
    }
#else
    roots << QDir::homePath();
#endif
    return roots;
}

void FileIndex::cancelBuild() {
    m_cancel = true;
}

void FileIndex::rebuild(const QStringList& roots) {
    if (m_building.load())
        cancelBuild();
    joinThread();
    m_cancel = false;
    m_building = true;
    startThread([this, roots]() {
        auto data = std::make_shared<Data>();
        data->roots = roots;
        const auto tick = [this, &data]() {
            const qint64 n = data->offsets.size();
            QMetaObject::invokeMethod(this, [this, n]() { emit buildProgress(n); }, Qt::QueuedConnection);
        };
        bool completed = true;
        for (const QString& root : roots) {
            if (!walk(root, m_cancel, *data, tick)) {
                completed = false;
                break;
            }
        }
        if (completed) {
            data->builtAt = QDateTime::currentDateTime();
            data->finishLower();
            // Persist (compressed) so the next start is instant. Written atomically.
            QByteArray raw;
            {
                QDataStream out(&raw, QIODevice::WriteOnly);
                out.setVersion(QDataStream::Qt_6_0);
                out << data->roots << data->builtAt << data->dirs << data->dirIndex << data->names;
            }
            QSaveFile file(m_persistPath);
            QDir().mkpath(QFileInfo(m_persistPath).absolutePath());
            if (file.open(QIODevice::WriteOnly)) {
                QDataStream head(&file);
                head.setVersion(QDataStream::Qt_6_0);
                head << kMagic << kVersion << qCompress(raw, 3);
                file.commit();
            }
            {
                std::lock_guard<std::mutex> lock(m_mutex);
                m_data = data;
            }
        }
        m_building = false;
        QMetaObject::invokeMethod(this, [this]() { emit ready(); }, Qt::QueuedConnection);
    });
}

void FileIndex::loadFromDisk() {
    if (m_building.load() || !QFileInfo::exists(m_persistPath))
        return;
    startThread([this]() {
        // However this load ends, tell the listeners when nothing usable came out of it, so a waiting
        // search can fall back to building a fresh index instead of waiting forever.
        struct NotifyIfEmpty {
            FileIndex* self;
            ~NotifyIfEmpty() {
                if (!self->hasData())
                    QMetaObject::invokeMethod(self, [s = self]() { emit s->ready(); }, Qt::QueuedConnection);
            }
        } notifyIfEmpty{ this };
        QFile file(m_persistPath);
        if (!file.open(QIODevice::ReadOnly))
            return;
        QDataStream head(&file);
        head.setVersion(QDataStream::Qt_6_0);
        quint32 magic = 0, version = 0;
        QByteArray compressed;
        head >> magic >> version >> compressed;
        if (head.status() != QDataStream::Ok || magic != kMagic || version != kVersion) {
            m_loadFailed = true; // unknown/old format: ignore it, it will be rebuilt on demand
            return;
        }
        const QByteArray raw = qUncompress(compressed);
        if (raw.isEmpty()) {
            m_loadFailed = true;
            return;
        }
        QDataStream in(raw);
        in.setVersion(QDataStream::Qt_6_0);
        auto data = std::make_shared<Data>();
        in >> data->roots >> data->builtAt >> data->dirs >> data->dirIndex >> data->names;
        if (in.status() != QDataStream::Ok) {
            m_loadFailed = true;
            return;
        }
        data->offsets.reserve(data->dirIndex.size());
        int start = 0;
        for (int i = 0; i < data->names.size(); ++i) {
            if (data->names.at(i) == QLatin1Char('\n')) {
                data->offsets.push_back(start);
                start = i + 1;
            }
        }
        if (data->offsets.size() != data->dirIndex.size()) {
            m_loadFailed = true; // inconsistent file
            return;
        }
        data->finishLower();
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_data = data;
        }
        QMetaObject::invokeMethod(this, [this]() { emit ready(); }, Qt::QueuedConnection);
    });
}

QVector<SearchResult> FileIndex::search(const QString& pattern, int maxResults) const {
    std::shared_ptr<const Data> data;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        data = m_data;
    }
    QVector<SearchResult> results;
    if (!data || pattern.trimmed().isEmpty())
        return results;

    // One matcher per ';'-separated term. The literal part of each term (its longest run without
    // wildcards) is located with a plain indexOf over the lowercase names -- that is what makes this
    // instant -- and only those candidates are verified: a plain word needs no verification, a
    // wildcard term is checked against its anchored wildcard regex.
    struct Term {
        QString needle;
        QRegularExpression regex;
        bool verify = false;
    };
    QVector<Term> terms;
    for (const QString& raw : pattern.split(QLatin1Char(';'), Qt::SkipEmptyParts)) {
        const QString t = raw.trimmed();
        if (t.isEmpty())
            continue;
        Term term;
        if (t.contains(QLatin1Char('*')) || t.contains(QLatin1Char('?'))) {
            term.regex = QRegularExpression(QRegularExpression::wildcardToRegularExpression(t),
                                            QRegularExpression::CaseInsensitiveOption);
            term.verify = true;
            QString best;
            for (const QString& piece : t.split(QRegularExpression(QStringLiteral("[*?]")), Qt::SkipEmptyParts)) {
                if (piece.size() > best.size())
                    best = piece;
            }
            term.needle = lowerSameLength(best); // empty (e.g. "???") = no literal: every entry is a candidate
        } else {
            term.needle = lowerSameLength(t);
        }
        terms.push_back(term);
    }
    if (terms.isEmpty())
        return results;

    const int total = int(data->offsets.size());
    QVector<char> seen(total, 0); // an entry hit by several terms is reported once
    const auto emitEntry = [&](int entry) {
        const QString path = data->pathOf(entry);
        const QFileInfo info(path);
        if (!info.exists()) // deleted since the snapshot
            return;
        SearchResult r;
        r.path = path;
        r.sizeBytes = info.isDir() ? 0 : info.size();
        r.modified = info.lastModified();
        results.push_back(std::move(r));
    };
    const auto nameOf = [&](int entry) {
        const int start = data->offsets.at(entry);
        const int end = data->names.indexOf(QLatin1Char('\n'), start);
        return QStringView(data->names).mid(start, end - start);
    };

    for (const Term& term : std::as_const(terms)) {
        if (term.needle.isEmpty()) {
            for (int e = 0; e < total && results.size() < maxResults; ++e) {
                if (!seen[e] && term.regex.match(nameOf(e)).hasMatch()) {
                    seen[e] = 1;
                    emitEntry(e);
                }
            }
            continue;
        }
        int from = 0;
        while (results.size() < maxResults) {
            const int pos = int(data->lowerNames.indexOf(term.needle, from));
            if (pos < 0)
                break;
            // Entry owning this position (last offset <= pos).
            const auto it = std::upper_bound(data->offsets.constBegin(), data->offsets.constEnd(), pos);
            const int entry = int(it - data->offsets.constBegin()) - 1;
            from = (entry + 1 < total) ? data->offsets.at(entry + 1) : int(data->lowerNames.size());
            if (entry < 0 || seen[entry])
                continue;
            if (term.verify && !term.regex.match(nameOf(entry)).hasMatch())
                continue;
            seen[entry] = 1;
            emitEntry(entry);
        }
    }
    return results;
}

} // namespace rc::filesystem
