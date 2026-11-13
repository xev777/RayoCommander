// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "operations/CopyOptions.h"
#include "operations/CopyProgress.h"

#include <QDialog>
#include <QElapsedTimer>
#include <QVector>
#include <QPair>
#include <QString>

#include <atomic>
#include <functional>

class QLabel;
class QProgressBar;
class QPushButton;
class QComboBox;
class QSpinBox;
class QHBoxLayout;
class QToolButton;
class QThread;
class QVBoxLayout;
class QScrollArea;

namespace rc::operations {
class CopyJob;
}

namespace rc::ui {

/// One row: description, current-file name, a thin current-file bar plus the overall
/// bar (same two-bar idea ProgressDialog used), status/speed, Pausar/Reanudar + Cancelar.
class TransferRowWidget : public QWidget {
    Q_OBJECT
public:
    explicit TransferRowWidget(operations::CopyJob* job, const QString& description, QWidget* parent = nullptr);
    ~TransferRowWidget() override;

    /// A finished COPY can be verified byte by byte against its source (a move leaves no source to compare).
    void setCanVerify(bool canVerify) { m_canVerify = canVerify; }

    operations::CopyJob* job() const { return m_job; }
    /// True once the transfer is over (completed, failed or cancelled): the row only remains as a
    /// record, and its button removes it from the list.
    bool isFinished() const { return m_finished; }

    /// Called with the chosen policy when the user presses "Reintentar" on a finished row that left files
    /// skipped or failed. Without a handler the button never appears.
    void setRetryHandler(std::function<void(operations::OverwritePolicy)> handler) { m_retry = std::move(handler); }

public slots:
    void onProgress(const rc::operations::CopyProgress& progress);
    void onFileFailed(const rc::operations::CopyError& error);
    void onFinished(const rc::operations::CopyResult& result);
    void setQueued();  // waiting its turn -- not started yet
    void setStarted(); // now the active transfer

signals:
    void cancelRequested();

private:
    void updatePauseButtonText();
    void togglePause();

    operations::CopyJob* m_job;
    QLabel* m_descriptionLabel;
    QLabel* m_currentFileLabel;
    QProgressBar* m_currentFileBar;
    QProgressBar* m_overallBar;
    QLabel* m_statusLabel;
    QPushButton* m_pauseButton;
    QPushButton* m_cancelButton;
    QHBoxLayout* m_buttonRow = nullptr;
    QToolButton* m_retryButton = nullptr;
    QPushButton* m_verifyButton = nullptr;
    bool m_canVerify = false;
    QVector<QPair<QString, QString>> m_pairs; // (source, destination) of everything this transfer wrote
    QThread* m_verifyThread = nullptr;
    std::atomic<bool> m_verifyCancel{false};
    void startVerify();
    std::function<void(operations::OverwritePolicy)> m_retry;

    QElapsedTimer m_speedTimer;
    qint64 m_lastBytesForSpeed = 0;
    bool m_started = false;
    bool m_finished = false;
};

/// "Administrador de cola de transferencias": groups every F5/F6 operation into one
/// non-modal window instead of a separate popup per operation, running them one at a
/// time (queued) with an optional shared speed cap and per-row pause/resume. MainWindow
/// owns a single instance, created lazily on the first transfer and reused/shown again
/// for every one after that.
class TransferQueueDialog : public QDialog {
    Q_OBJECT
public:
    explicit TransferQueueDialog(QWidget* parent = nullptr);

    /// Adds `job` to the queue with `description` and shows the window. Starts
    /// immediately if the queue was empty, otherwise waits for everything ahead of it.
    /// The dialog takes ownership of `job` (deleteLater() once it finishes); the caller
    /// must not touch job->start() or delete it.
    /// `retry` (optional) lets a finished row offer "Reintentar" with another overwrite policy.
    void enqueue(operations::CopyJob* job, const QString& description,
                 std::function<void(operations::OverwritePolicy)> retry = {}, bool canVerify = false);

    /// "If the file already exists" choice shown in this window (same values as OptionsDialog / AppSettings).
    void setOverwritePolicy(int policy);

signals:
    /// The user picked another policy here; it applies to the NEXT transfers (running ones keep theirs).
    void overwritePolicyChanged(int policy);

    /// Forwarded from the underlying CopyJob so MainWindow can still refresh panels /
    /// push an undo entry exactly as it did when each operation had its own dialog.
    void jobFinished(operations::CopyJob* job, rc::operations::CopyResult result);

private:
    struct Entry {
        operations::CopyJob* job;
        TransferRowWidget* row;
        bool started = false;
    };

    void startNextIfIdle();
    void applySpeedLimit();

    QVBoxLayout* m_rowsLayout;
    QSpinBox* m_speedLimitSpin;
    QComboBox* m_policyCombo;
    QVector<Entry> m_queue;
    bool m_running = false;
};

} // namespace rc::ui
