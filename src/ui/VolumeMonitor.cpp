// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/VolumeMonitor.h"

#include <QCoreApplication>
#include <QDir>
#include <QMetaObject>
#include <QStorageInfo>
#include <QThread>
#include <QTimer>

namespace rc::ui {

namespace {

/// Lives on the worker thread: scans on a timer and reports each snapshot back as a queued signal.
class VolumeScanner : public QObject {
    Q_OBJECT
public:
    VolumeScanner() {
        m_timer = new QTimer(this);
        connect(m_timer, &QTimer::timeout, this, &VolumeScanner::scan);
    }
public slots:
    void start() {
        scan();
        m_timer->start(3000); // frequent enough to notice a just-plugged USB drive
    }
    void scan() {
        QVector<VolumeInfo> volumes;
        for (const QStorageInfo& info : QStorageInfo::mountedVolumes()) {
            if (!info.isValid() || !info.isReady())
                continue;
            VolumeInfo v;
            v.rootPath = info.rootPath();
            v.name = info.name();
            v.bytesAvailable = info.bytesAvailable();
            v.bytesTotal = info.bytesTotal();
            volumes.push_back(std::move(v));
        }
        emit scanned(volumes);
    }
signals:
    void scanned(QVector<rc::ui::VolumeInfo> volumes);

private:
    QTimer* m_timer = nullptr;
};

bool sameSnapshot(const QVector<VolumeInfo>& a, const QVector<VolumeInfo>& b) {
    if (a.size() != b.size())
        return false;
    for (int i = 0; i < a.size(); ++i) {
        if (a[i].rootPath != b[i].rootPath || a[i].name != b[i].name || a[i].bytesAvailable != b[i].bytesAvailable
            || a[i].bytesTotal != b[i].bytesTotal)
            return false;
    }
    return true;
}

} // namespace

VolumeMonitor& VolumeMonitor::instance() {
    static VolumeMonitor* monitor = new VolumeMonitor; // parented to qApp below; lives for the whole run
    return *monitor;
}

VolumeMonitor::VolumeMonitor() : QObject(QCoreApplication::instance()) {
    qRegisterMetaType<QVector<rc::ui::VolumeInfo>>();
    m_thread = new QThread(this);
    auto* scanner = new VolumeScanner;
    m_worker = scanner;
    scanner->moveToThread(m_thread);
    connect(m_thread, &QThread::finished, scanner, &QObject::deleteLater);
    connect(m_thread, &QThread::started, scanner, &VolumeScanner::start);
    connect(scanner, &VolumeScanner::scanned, this, [this](QVector<rc::ui::VolumeInfo> volumes) {
        if (sameSnapshot(volumes, m_volumes))
            return;
        m_volumes = std::move(volumes);
        emit changed();
    });
    m_thread->start();
}

VolumeMonitor::~VolumeMonitor() {
    if (m_thread) {
        m_thread->quit();
        m_thread->wait(3000);
    }
}

const VolumeInfo* VolumeMonitor::volumeFor(const QString& path) const {
    const QString normalized = QDir::fromNativeSeparators(path);
    const VolumeInfo* best = nullptr;
    for (const VolumeInfo& v : m_volumes) {
        const QString root = QDir::fromNativeSeparators(v.rootPath);
        if (normalized.startsWith(root, Qt::CaseInsensitive) && (!best || root.size() > best->rootPath.size()))
            best = &v;
    }
    return best;
}

void VolumeMonitor::refreshNow() {
    if (m_worker)
        QMetaObject::invokeMethod(m_worker, "scan", Qt::QueuedConnection);
}

} // namespace rc::ui

#include "VolumeMonitor.moc"
