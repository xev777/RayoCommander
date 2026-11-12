// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/TransferQueueDialog.h"
#include "ui/HelpDialog.h"
#include "operations/CopyJob.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QVBoxLayout>

#include <algorithm>

namespace rc::ui {

using namespace rc::operations;

namespace {
QString formatBytes(qint64 bytes) {
    static const char* units[] = { "B", "KB", "MB", "GB", "TB" };
    double value = static_cast<double>(bytes);
    int unit = 0;
    while (value >= 1024.0 && unit < 4) {
        value /= 1024.0;
        ++unit;
    }
    return QStringLiteral("%1 %2").arg(value, 0, 'f', 1).arg(units[unit]);
}

void setElidedText(QLabel* label, const QString& text) {
    label->setText(label->fontMetrics().elidedText(text, Qt::ElideMiddle, qMax(120, label->width() - 4)));
    label->setToolTip(text);
}
} // namespace

TransferRowWidget::TransferRowWidget(CopyJob* job, const QString& description, QWidget* parent)
    : QWidget(parent), m_job(job) {
    m_descriptionLabel = new QLabel(description, this);
    QFont boldFont = m_descriptionLabel->font();
    boldFont.setBold(true);
    m_descriptionLabel->setFont(boldFont);

    m_currentFileLabel = new QLabel(tr("En cola..."), this);
    m_currentFileBar = new QProgressBar(this);
    m_currentFileBar->setRange(0, 100);
    m_currentFileBar->setMaximumHeight(8);
    m_currentFileBar->setTextVisible(false);

    m_overallBar = new QProgressBar(this);
    m_overallBar->setRange(0, 100);

    m_statusLabel = new QLabel(this);

    // Texts here change on every progress tick (file name, speed). If their width fed into the layout the
    // whole row (and the window) would jitter, so the labels take whatever width is available and never
    // ask for more; the file name is elided to that width.
    for (QLabel* label : {m_descriptionLabel, m_currentFileLabel, m_statusLabel})
        label->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    m_statusLabel->setMinimumHeight(m_statusLabel->fontMetrics().height());

    m_pauseButton = new QPushButton(tr("Pausar"), this);
    m_pauseButton->setEnabled(false);
    m_cancelButton = new QPushButton(tr("Cancelar"), this);
    m_cancelButton->setToolTip(tr("Detiene esta transferencia."));

    connect(m_pauseButton, &QPushButton::clicked, this, &TransferRowWidget::togglePause);
    connect(m_cancelButton, &QPushButton::clicked, this, &TransferRowWidget::cancelRequested);

    auto* buttonRow = new QHBoxLayout;
    buttonRow->addWidget(m_statusLabel, 1);
    buttonRow->addWidget(m_pauseButton);
    buttonRow->addWidget(m_cancelButton);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(m_descriptionLabel);
    layout->addWidget(m_currentFileLabel);
    layout->addWidget(m_currentFileBar);
    layout->addWidget(m_overallBar);
    layout->addLayout(buttonRow);

    auto* separator = new QFrame(this);
    separator->setFrameShape(QFrame::HLine);
    layout->addWidget(separator);

    m_speedTimer.start();
}

void TransferRowWidget::setQueued() {
    m_currentFileLabel->setText(tr("En cola..."));
    m_statusLabel->setText(tr("Esperando su turno"));
}

void TransferRowWidget::setStarted() {
    m_started = true;
    m_pauseButton->setEnabled(true);
    m_speedTimer.restart();
    m_lastBytesForSpeed = 0;
}

void TransferRowWidget::onProgress(const CopyProgress& progress) {
    const int filePercent = progress.currentFileTotalBytes > 0
        ? static_cast<int>(progress.currentFileBytesCopied * 100 / progress.currentFileTotalBytes)
        : 0;
    m_currentFileBar->setValue(filePercent);
    setElidedText(m_currentFileLabel, progress.currentFile.isEmpty() ? tr("...") : progress.currentFile);

    const int overallPercent =
        progress.totalFiles > 0 ? static_cast<int>(progress.filesCopied * 100 / progress.totalFiles) : 0;
    m_overallBar->setValue(overallPercent);

    // Speed from the delta since the last progress tick -- coarse (one sample, not a
    // rolling average) but that matches the ~100ms tick rate CopyJob already throttles
    // progressChanged to, so it reads as reasonably live without extra bookkeeping.
    const qint64 elapsedMs = m_speedTimer.restart();
    const qint64 deltaBytes = progress.bytesCopied - m_lastBytesForSpeed;
    m_lastBytesForSpeed = progress.bytesCopied;
    const double bytesPerSec = elapsedMs > 0 ? (double(deltaBytes) * 1000.0 / double(elapsedMs)) : 0.0;

    m_statusLabel->setText(tr("%1/%2 archivos — %3/%4 — %5/s")
                                .arg(progress.filesCopied)
                                .arg(progress.totalFiles)
                                .arg(formatBytes(progress.bytesCopied), formatBytes(progress.totalBytes),
                                     formatBytes(qint64(bytesPerSec))));
}

void TransferRowWidget::onFileFailed(const CopyError& error) {
    m_statusLabel->setToolTip(m_statusLabel->toolTip() + QStringLiteral("\n%1: %2").arg(error.path, error.message));
}

void TransferRowWidget::onFinished(const CopyResult& result) {
    m_pauseButton->setEnabled(false);
    m_finished = true;
    m_cancelButton->setText(tr("Quitar de la lista"));
    m_cancelButton->setToolTip(tr("Solo elimina esta fila del historial. No borra ni deshace nada de lo copiado o movido."));

    const QString status = result.wasCancelled ? tr("Cancelado")
                           : (result.errors.isEmpty() ? tr("Completado") : tr("Terminado con errores"));
    m_currentFileBar->setValue(100);
    m_overallBar->setValue(100);
    setElidedText(m_currentFileLabel, status);
    m_statusLabel->setText(tr("%1: %2/%3 archivos, %4%5")
                                .arg(status)
                                .arg(result.filesCopied)
                                .arg(result.totalFiles)
                                .arg(formatBytes(result.bytesCopied))
                                .arg(result.errors.isEmpty() ? QString()
                                                              : tr(" — %1 error(es)").arg(result.errors.size())));
    if (!result.errors.isEmpty()) {
        // Surface the (first) reason right in the row -- e.g. "Espacio insuficiente..." -- rather than
        // only in a tooltip nobody hovers.
        m_statusLabel->setText(m_statusLabel->text() + QStringLiteral("\n") + result.errors.first().message);
        m_statusLabel->setWordWrap(true);
    }
    // A Skip-policy conflict counts as "completed" but writes nothing (and a move leaves the
    // source in place) -- say so, otherwise "Completado 1/1" looks like the file was moved.
    const qint64 skipped = result.filesCopied - result.completedPairs.size();
    if (skipped > 0 && !result.wasCancelled) {
        m_statusLabel->setText(m_statusLabel->text()
                               + tr(" — %1 omitido(s): ya existían en el destino (el origen no se tocó). "
                                    "Cambia la política en Opciones para sobrescribir o renombrar.")
                                     .arg(skipped));
        m_statusLabel->setWordWrap(true);
    }
}

void TransferRowWidget::updatePauseButtonText() {
    m_pauseButton->setText(m_job->isPaused() ? tr("Reanudar") : tr("Pausar"));
}

void TransferRowWidget::togglePause() {
    if (m_job->isPaused())
        m_job->resume();
    else
        m_job->pause();
    updatePauseButtonText();
}

TransferQueueDialog::TransferQueueDialog(QWidget* parent) : QDialog(parent) {
    setWindowTitle(tr("Transferencias"));
    setModal(false);
    resize(520, 480);

    auto* speedRow = new QHBoxLayout;
    speedRow->addWidget(new QLabel(tr("Límite de velocidad:"), this));
    m_speedLimitSpin = new QSpinBox(this);
    m_speedLimitSpin->setRange(0, 10000);
    m_speedLimitSpin->setSpecialValueText(tr("Sin límite"));
    m_speedLimitSpin->setSuffix(tr(" MB/s"));
    m_speedLimitSpin->setToolTip(
        tr("Limita la velocidad agregada de la transferencia activa -- útil para dejar ancho de banda de "
           "disco/red libre para otra cosa mientras copias muchos archivos."));
    connect(m_speedLimitSpin, &QSpinBox::valueChanged, this, &TransferQueueDialog::applySpeedLimit);
    speedRow->addWidget(m_speedLimitSpin);
    speedRow->addStretch(1);
    auto* clearButton = new QPushButton(tr("Limpiar completadas"), this);
    clearButton->setToolTip(tr("Quita de la lista todas las transferencias que ya terminaron. No toca ningún archivo."));
    connect(clearButton, &QPushButton::clicked, this, [this]() {
        for (auto* row : findChildren<TransferRowWidget*>()) {
            if (row->isFinished())
                row->deleteLater();
        }
    });
    speedRow->addWidget(clearButton);
    speedRow->addWidget(HelpDialog::addHelpButton(this, QStringLiteral("transfers")));

    auto* scrollArea = new QScrollArea(this);
    scrollArea->setWidgetResizable(true);
    auto* rowsContainer = new QWidget(scrollArea);
    m_rowsLayout = new QVBoxLayout(rowsContainer);
    m_rowsLayout->addStretch(1);
    scrollArea->setWidget(rowsContainer);

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(speedRow);
    layout->addWidget(scrollArea, 1);
}

void TransferQueueDialog::enqueue(CopyJob* job, const QString& description) {
    auto* row = new TransferRowWidget(job, description, this);
    // Insert before the trailing stretch, so new rows stack top-to-bottom in queue order.
    m_rowsLayout->insertWidget(m_rowsLayout->count() - 1, row);

    connect(job, &CopyJob::progressChanged, row, &TransferRowWidget::onProgress);
    connect(job, &CopyJob::fileFailed, row, &TransferRowWidget::onFileFailed);
    connect(job, &CopyJob::finished, row, &TransferRowWidget::onFinished);
    connect(row, &TransferRowWidget::cancelRequested, this, [this, job, row]() {
        const int index = std::find_if(m_queue.begin(), m_queue.end(),
                                        [job](const Entry& e) { return e.job == job; })
                           - m_queue.begin();
        if (index < 0 || index >= m_queue.size()) {
            // Not in the queue any more: the job already finished and was deleted (see the
            // finished handler below), so this click is the row's "Quitar" on a completed
            // transfer. `job` is dangling here -- only remove the row, never touch the job.
            row->deleteLater();
        } else if (!m_queue[index].started) {
            // Never started: just drop it from the queue, nothing to cancel/finish.
            m_queue.removeAt(index);
            row->deleteLater();
            job->deleteLater();
        } else {
            job->cancel();
        }
    });
    connect(job, &CopyJob::finished, this, [this, job](const CopyResult& result) {
        emit jobFinished(job, result);
        m_running = false;
        const int index = std::find_if(m_queue.begin(), m_queue.end(),
                                        [job](const Entry& e) { return e.job == job; })
                           - m_queue.begin();
        if (index >= 0 && index < m_queue.size())
            m_queue.removeAt(index);
        job->deleteLater();
        startNextIfIdle();
    });

    m_queue.push_back({ job, row, false });
    show();
    raise();
    startNextIfIdle();
}

void TransferQueueDialog::startNextIfIdle() {
    if (m_running)
        return;
    for (Entry& entry : m_queue) {
        if (entry.started)
            continue;
        entry.started = true;
        m_running = true;
        entry.row->setStarted();
        applySpeedLimit();
        entry.job->start();
        return;
    }
}

void TransferQueueDialog::applySpeedLimit() {
    if (!m_running || m_queue.isEmpty())
        return;
    const int mbps = m_speedLimitSpin->value();
    m_queue.first().job->setSpeedLimitBytesPerSecond(mbps > 0 ? qint64(mbps) * 1024 * 1024 : 0);
}

} // namespace rc::ui
