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
#include <QTimer>

#include <algorithm>
#include <cstring>
#include <functional>
#include <thread>
#include <vector>

#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif

namespace rc::filesystem {

namespace {

constexpr quint32 kMagic = 0x52434958; // "RCIX"
constexpr quint32 kVersion = 3;
constexpr int kIdleUnloadMs = 2 * 60 * 1000;

bool isSkippedDirName(const QString& name) {
    // Windows bookkeeping folders: huge, not useful to search, and mostly access-denied anyway.
    return name == QLatin1String("$Recycle.Bin") || name == QLatin1String("System Volume Information");
}

inline unsigned char foldAscii(unsigned char c) {
    return (c >= 'A' && c <= 'Z') ? static_cast<unsigned char>(c + 32) : c;
}

/// Lowercases only the ASCII letters of UTF-8 bytes (leaving multi-byte sequences untouched, so the
/// length never changes).
QByteArray foldBytes(QByteArray bytes) {
    for (char& c : bytes)
        c = static_cast<char>(foldAscii(static_cast<unsigned char>(c)));
    return bytes;
}

/// Position of `needle` (already ASCII-folded) in `hay` at or after `from`, comparing ASCII letters
/// case-insensitively; -1 if absent. The first byte is located with memchr for both its cases, so the
/// scan runs at memory speed and only candidate positions are compared in full.
int foldedIndexOf(const QByteArray& hay, const QByteArray& needle, int from) {
    const int n = needle.size();
    const int h = hay.size();
    if (n == 0 || from < 0 || from > h - n)
        return -1;
    const char* base = hay.constData();
    const unsigned char first = static_cast<unsigned char>(needle.at(0));
    const unsigned char firstUpper = (first >= 'a' && first <= 'z') ? static_cast<unsigned char>(first - 32) : first;
    const int last = h - n; // last valid start

    const auto nextOf = [&](unsigned char byte, int start) -> int {
        if (start > last)
            return -1;
        const void* p = std::memchr(base + start, byte, static_cast<size_t>(last - start + 1));
        return p ? static_cast<int>(static_cast<const char*>(p) - base) : -1;
    };

    int posLower = nextOf(first, from);
    int posUpper = firstUpper != first ? nextOf(firstUpper, from) : -1;
    while (posLower >= 0 || posUpper >= 0) {
        const bool useLower = posLower >= 0 && (posUpper < 0 || posLower <= posUpper);
        const int pos = useLower ? posLower : posUpper;
        bool match = true;
        for (int i = 1; i < n; ++i) {
            if (foldAscii(static_cast<unsigned char>(base[pos + i])) != static_cast<unsigned char>(needle.at(i))) {
                match = false;
                break;
            }
        }
        if (match)
            return pos;
        if (useLower)
            posLower = nextOf(first, pos + 1);
        else
            posUpper = nextOf(firstUpper, pos + 1);
    }
    return -1;
}

} // namespace

bool FileIndex::isConsistent(const Data& d) {
    const int entries = int(d.offsets.size());
    const int dirs = int(d.dirParent.size());
    if (d.dirIndex.size() != entries || d.dirNameOffset.size() != dirs)
        return false;
    if ((!d.names.isEmpty() && d.names.back() != '\n') || (!d.dirNames.isEmpty() && d.dirNames.back() != '\n'))
        return false;
    // Every index must stay inside its table, entry offsets must increase (so each entry owns a distinct
    // name) and a folder's parent must be an *earlier* folder -- which also rules out parent cycles that
    // would make dirPath() loop forever.
    int previous = -1;
    for (int i = 0; i < entries; ++i) {
        const int offset = d.offsets.at(i);
        if (offset <= previous || offset >= d.names.size() || d.dirIndex.at(i) < 0 || d.dirIndex.at(i) >= dirs)
            return false;
        previous = offset;
    }
    for (int i = 0; i < dirs; ++i) {
        if (d.dirParent.at(i) < -1 || d.dirParent.at(i) >= i || d.dirNameOffset.at(i) < 0
            || d.dirNameOffset.at(i) >= d.dirNames.size())
            return false;
    }
    return true;
}

QString FileIndex::Data::dirPath(int dir) const {
    QStringList parts;
    for (int d = dir; d >= 0; d = dirParent.at(d)) {
        const int start = dirNameOffset.at(d);
        const int end = dirNames.indexOf('\n', start);
        parts.prepend(QString::fromUtf8(dirNames.constData() + start, end - start));
    }
    QString path;
    for (const QString& part : std::as_const(parts)) {
        path += part;
        if (!path.endsWith(QLatin1Char('/')))
            path += QLatin1Char('/');
    }
    return path;
}

QString FileIndex::Data::nameOf(int entry) const {
    const int start = offsets.at(entry);
    const int end = names.indexOf('\n', start);
    return QString::fromUtf8(names.constData() + start, end - start);
}

QString FileIndex::Data::pathOf(int entry) const {
    return dirPath(dirIndex.at(entry)) + nameOf(entry);
}

namespace {

int addDir(FileIndex::Data& d, int parent, const QString& ownName) {
    const int id = int(d.dirParent.size());
    d.dirNameOffset.push_back(int(d.dirNames.size()));
    d.dirParent.push_back(parent);
    d.dirNames += ownName.toUtf8();
    d.dirNames += '\n';
    return id;
}

void addEntry(FileIndex::Data& d, int dirId, const QString& name) {
    d.offsets.push_back(int(d.names.size()));
    d.dirIndex.push_back(dirId);
    d.names += name.toUtf8();
    d.names += '\n';
}

/// Walks `root` depth-first, appending every entry. Returns false if cancelled.
bool walk(const QString& root, const std::atomic<bool>& cancel, FileIndex::Data& d, const std::function<void()>& tick) {
    QString rootNormal = QDir::fromNativeSeparators(root);
    if (!rootNormal.endsWith(QLatin1Char('/')))
        rootNormal += QLatin1Char('/');
#ifdef Q_OS_WIN
    std::function<bool(const QString&, int, const QString&)> rec = [&](const QString& dir, int parent, const QString& ownName) -> bool {
        WIN32_FIND_DATAW fd;
        const QString pattern = QDir::toNativeSeparators(dir) + QStringLiteral("\\*");
        HANDLE h = FindFirstFileExW(reinterpret_cast<LPCWSTR>(pattern.utf16()), FindExInfoBasic, &fd,
                                    FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH);
        if (h == INVALID_HANDLE_VALUE)
            return true; // unreadable folder: skip it, keep going
        const QString prefix = dir.endsWith(QLatin1Char('/')) ? dir : dir + QLatin1Char('/');
        const int dirId = addDir(d, parent, ownName);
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
                    subdirs << name;
            }
            if ((d.offsets.size() & 0x3FFF) == 0)
                tick();
        } while (FindNextFileW(h, &fd));
        FindClose(h);
        for (const QString& sub : subdirs) {
            if (!rec(prefix + sub, dirId, sub))
                return false;
        }
        return true;
    };
    return rec(rootNormal, -1, rootNormal);
#else
    std::function<bool(const QString&, int, const QString&)> rec = [&](const QString& dir, int parent, const QString& ownName) -> bool {
        const QString prefix = dir.endsWith(QLatin1Char('/')) ? dir : dir + QLatin1Char('/');
        const int dirId = addDir(d, parent, ownName);
        const auto infos = QDir(dir).entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System);
        QStringList subdirs;
        for (const QFileInfo& info : infos) {
            if (cancel.load(std::memory_order_relaxed))
                return false;
            addEntry(d, dirId, info.fileName());
            if (info.isDir() && !isSkippedDirName(info.fileName()) && !isSymlinkOrJunction(info.absoluteFilePath()))
                subdirs << info.fileName();
            if ((d.offsets.size() & 0x3FFF) == 0)
                tick();
        }
        for (const QString& sub : subdirs) {
            if (!rec(prefix + sub, dirId, sub))
                return false;
        }
        return true;
    };
    return rec(rootNormal, -1, rootNormal);
#endif
}

} // namespace

FileIndex::FileIndex(QString persistPath, QObject* parent) : QObject(parent), m_persistPath(std::move(persistPath)) {
    qRegisterMetaType<QVector<rc::filesystem::SearchResult>>();
    m_idleTimer = new QTimer(this);
    m_idleTimer->setSingleShot(true);
    m_idleTimer->setInterval(kIdleUnloadMs);
    connect(m_idleTimer, &QTimer::timeout, this, [this]() {
        if (!m_building.load())
            unload();
    });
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
    // An index of millions of names needs hundreds of MB while it is being built or loaded: on a machine
    // short of memory the allocation throws. An exception escaping a thread would call std::terminate and
    // abort the whole application, so every worker body is guarded -- a failure just leaves "no index".
    m_thread.reset(QThread::create([this, work = std::move(work)]() {
        const auto failed = [this]() {
            m_loadFailed = true;
            m_building = false;
            QMetaObject::invokeMethod(this, [this]() { emit ready(); }, Qt::QueuedConnection);
        };
        try {
            work();
        } catch (const std::bad_alloc&) {
            qWarning("FileIndex: sin memoria suficiente para el indice de busqueda");
            failed();
        } catch (const std::exception& e) {
            qWarning("FileIndex: error inesperado: %s", e.what());
            failed();
        } catch (...) {
            qWarning("FileIndex: error desconocido");
            failed();
        }
    }));
    m_thread->start();
}

void FileIndex::touch() {
    if (hasData())
        m_idleTimer->start();
}

void FileIndex::unload() {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_data.reset();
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
    m_loadFailed = false;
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
            // Trim the growth slack of the big buffers before keeping them.
            data->names.squeeze();
            data->dirNames.squeeze();
            data->offsets.squeeze();
            data->dirIndex.squeeze();
            data->dirNameOffset.squeeze();
            data->dirParent.squeeze();
            // Persist (compressed) so the next use is quick. Written atomically.
            {
                QByteArray raw;
                {
                    QDataStream out(&raw, QIODevice::WriteOnly);
                    out.setVersion(QDataStream::Qt_6_0);
                    out << data->roots << data->builtAt << data->names << data->offsets << data->dirIndex
                        << data->dirNames << data->dirNameOffset << data->dirParent;
                }
                QSaveFile file(m_persistPath);
                QDir().mkpath(QFileInfo(m_persistPath).absolutePath());
                if (file.open(QIODevice::WriteOnly)) {
                    QDataStream head(&file);
                    head.setVersion(QDataStream::Qt_6_0);
                    head << kMagic << kVersion << qCompress(raw, 3);
                    file.commit();
                }
            } // `raw` (a full extra copy) is freed here
            {
                std::lock_guard<std::mutex> lock(m_mutex);
                m_data = data;
            }
        }
        m_building = false;
        QMetaObject::invokeMethod(this, [this]() {
            m_idleTimer->start();
            emit ready();
        }, Qt::QueuedConnection);
    });
}

void FileIndex::loadFromDisk() {
    if (m_building.load() || !QFileInfo::exists(m_persistPath))
        return;
    m_building = true; // "busy": the UI shows a status while the snapshot is being read
    startThread([this]() {
        // However this load ends, clear the busy flag and tell the listeners (so a waiting search can
        // fall back to building a fresh index instead of waiting forever).
        struct Finish {
            FileIndex* self;
            ~Finish() {
                self->m_building = false;
                QMetaObject::invokeMethod(self, [s = self]() {
                    if (s->hasData())
                        s->m_idleTimer->start();
                    emit s->ready();
                }, Qt::QueuedConnection);
            }
        } finish{ this };

        QFile file(m_persistPath);
        if (!file.open(QIODevice::ReadOnly)) {
            m_loadFailed = true;
            return;
        }
        QDataStream head(&file);
        head.setVersion(QDataStream::Qt_6_0);
        quint32 magic = 0, version = 0;
        QByteArray compressed;
        head >> magic >> version >> compressed;
        if (head.status() != QDataStream::Ok || magic != kMagic || version != kVersion) {
            m_loadFailed = true; // unknown/old format: ignore it, it will be rebuilt on demand
            return;
        }
        file.close();
        QByteArray raw = qUncompress(compressed);
        compressed = QByteArray(); // free the compressed copy right away
        if (raw.isEmpty()) {
            m_loadFailed = true;
            return;
        }
        auto data = std::make_shared<Data>();
        {
            QDataStream in(&raw, QIODevice::ReadOnly);
            in.setVersion(QDataStream::Qt_6_0);
            in >> data->roots >> data->builtAt >> data->names >> data->offsets >> data->dirIndex >> data->dirNames
                >> data->dirNameOffset >> data->dirParent;
            if (in.status() != QDataStream::Ok || data->offsets.size() != data->dirIndex.size()
                || data->dirNameOffset.size() != data->dirParent.size() || !isConsistent(*data)) {
                m_loadFailed = true; // truncated, inconsistent or tampered file: never index into it blindly
                return;
            }
        }
        raw = QByteArray(); // the decompressed stream is a whole extra copy: release it before publishing
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_data = data;
        }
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
    // wildcards) is located with a memory-speed scan over the names -- that is what makes this instant --
    // and only those candidates are verified: a plain word needs no verification, a wildcard term is
    // checked against its anchored wildcard regex. ASCII letters match case-insensitively; for other
    // letters the typed, lower- and upper-case spellings are each tried.
    struct Term {
        QVector<QByteArray> needles; // alternatives, all ASCII-folded; empty = every entry is a candidate
        QRegularExpression regex;
        bool verify = false;
    };
    const auto needlesFor = [](const QString& literal) {
        QVector<QByteArray> list;
        for (const QString& variant : { literal, literal.toLower(), literal.toUpper() }) {
            const QByteArray folded = foldBytes(variant.toUtf8());
            if (!folded.isEmpty() && !list.contains(folded))
                list.push_back(folded);
        }
        return list;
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
            if (!best.isEmpty())
                term.needles = needlesFor(best);
        } else {
            term.needles = needlesFor(t);
        }
        terms.push_back(std::move(term));
    }
    if (terms.isEmpty())
        return results;

    const int total = int(data->offsets.size());
    QVector<char> seen(total, 0); // an entry hit by several terms/needles is reported once
    QVector<int> hits;            // matching entries, in scan order (turned into results at the end)
    const auto emitEntry = [&](int entry) { hits.push_back(entry); };

    for (const Term& term : std::as_const(terms)) {
        if (term.needles.isEmpty()) {
            for (int e = 0; e < total && hits.size() < maxResults; ++e) {
                if (!seen[e] && term.regex.match(data->nameOf(e)).hasMatch()) {
                    seen[e] = 1;
                    emitEntry(e);
                }
            }
            continue;
        }
        for (const QByteArray& needle : term.needles) {
            int from = 0;
            while (hits.size() < maxResults) {
                const int pos = foldedIndexOf(data->names, needle, from);
                if (pos < 0)
                    break;
                // Entry owning this position (last offset <= pos).
                const auto it = std::upper_bound(data->offsets.constBegin(), data->offsets.constEnd(), pos);
                const int entry = int(it - data->offsets.constBegin()) - 1;
                from = (entry + 1 < total) ? data->offsets.at(entry + 1) : int(data->names.size());
                if (entry < 0 || seen[entry])
                    continue;
                if (term.verify && !term.regex.match(data->nameOf(entry)).hasMatch())
                    continue;
                seen[entry] = 1;
                emitEntry(entry);
            }
        }
    }

    // One stat per hit (existence, size, date) used to dominate broad queries -- 2000 hits took ~0.6 s when
    // done one after another. The stats are independent, so split them over a few threads.
    QVector<SearchResult> materialized(hits.size());
    QVector<char> alive(hits.size(), 0);
    const auto work = [&](int from, int to) {
        for (int i = from; i < to; ++i) {
            const QString path = data->pathOf(hits.at(i));
            const QFileInfo info(path);
            if (!info.exists()) // deleted since the snapshot
                continue;
            materialized[i].path = path;
            materialized[i].sizeBytes = info.isDir() ? 0 : info.size();
            materialized[i].modified = info.lastModified();
            alive[i] = 1;
        }
    };
    const int count = int(hits.size());
    const int threadCount = count < 64 ? 1 : qBound(2, int(std::thread::hardware_concurrency()), 8);
    if (threadCount == 1) {
        work(0, count);
    } else {
        std::vector<std::thread> pool;
        const int chunk = (count + threadCount - 1) / threadCount;
        for (int t = 0; t < threadCount; ++t)
            pool.emplace_back(work, t * chunk, qMin(count, (t + 1) * chunk));
        for (std::thread& th : pool)
            th.join();
    }
    for (int i = 0; i < count; ++i) {
        if (alive[i])
            results.push_back(std::move(materialized[i]));
    }
    return results;
}

} // namespace rc::filesystem
