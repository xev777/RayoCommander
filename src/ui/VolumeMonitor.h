// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>
#include <QString>
#include <QVector>

class QThread;
class QTimer;

namespace rc::ui {

struct VolumeInfo {
    QString rootPath;
    QString name;
    qint64 bytesAvailable = 0;
    qint64 bytesTotal = 0;
};

/// One shared, background watcher of the mounted drives and their free space.
///
/// QStorageInfo is a synchronous query per volume -- slow with network shares, optical drives or a
/// sleeping USB disk (it can block for seconds) -- and every panel/tab used to poll it on the UI
/// thread every two seconds. That showed up as periodic stutter while browsing. Now a single worker
/// thread does the polling and the UI only reads the last snapshot (an in-memory vector), so
/// listing drives or showing free space never touches the disk on the UI thread.
class VolumeMonitor : public QObject {
    Q_OBJECT
public:
    static VolumeMonitor& instance();

    /// Last snapshot (empty until the first scan finishes, a fraction of a second after start).
    const QVector<VolumeInfo>& volumes() const { return m_volumes; }
    /// The volume that holds `path` (longest matching root), or nullptr.
    const VolumeInfo* volumeFor(const QString& path) const;
    /// Ask for a fresh scan right away (e.g. after a copy finished).
    void refreshNow();

signals:
    /// The set of drives, or the free space on any of them, changed.
    void changed();

private:
    VolumeMonitor();
    ~VolumeMonitor() override;

    QVector<VolumeInfo> m_volumes;
    QThread* m_thread = nullptr;
    QObject* m_worker = nullptr;
};

} // namespace rc::ui

Q_DECLARE_METATYPE(QVector<rc::ui::VolumeInfo>)
