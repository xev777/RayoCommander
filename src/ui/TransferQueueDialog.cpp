// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/TransferQueueDialog.h"
#include "ui/HelpDialog.h"
#include "operations/CopyJob.h"
#include "operations/CopyVerify.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QComboBox>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QMenu>
#include <QSpinBox>
#include <QThread>
#include <QToolButton>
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
    m_buttonRow = buttonRow;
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

TransferRowWidget::~TransferRowWidget() {
    m_verifyCancel = true;
    if (m_verifyThread) {
        m_verifyThread->wait();
        delete m_verifyThread;
    }
}

void TransferRowWidget::startVerify() {
    if (m_verifyThread || m_pairs.isEmpty())
        return;
    m_verifyButton->setEnabled(false);
    m_verifyCancel = false;
    const auto pairs = m_pairs;
    m_verifyThread = QThread::create([this, pairs]() {
        const operations::VerifyResult result = operations::verifyCopies(
            pairs, m_verifyCancel, [this](qint64 done, qint64 total) {
                QMetaObject::invokeMethod(
                    this, [this, done, total]() { m_statusLabel->setText(tr("Verificando… %1 de %2 archivos").arg(done).arg(total)); },
                    Qt::QueuedConnection);
            });
        QMetaObject::invokeMethod(
            this,
            [this, result]() {
                const int bad = result.different.size() + result.unreadable.size();
                if (result.cancelled) {
                    m_statusLabel->setText(tr("Verificación cancelada."));
                } else if (bad == 0) {
                    m_statusLabel->setText(tr("✔ Verificado: los %1 archivos copiados son idénticos al original.").arg(result.checked));
                } else {
                    QStringList names = result.different + result.unreadable;
                    m_statusLabel->setText(tr("⚠ Verificación: %1 de %2 archivos NO coinciden con el original. Vuelve a copiarlos.")
                                               .arg(bad).arg(result.checked));
                    m_statusLabel->setToolTip(names.mid(0, 30).join(QLatin1Char('\n')));
                }
                m_statusLabel->setWordWrap(true);
            },
            Qt::QueuedConnection);
    });
    m_verifyThread->start();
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

    // Overall bar follows the volume (bytes), the same basis as the "x/y" byte label beside it.
    // Falls back to the file count only when every file is empty (no bytes to measure).
    const int overallPercent = progress.totalBytes > 0
        ? static_cast<int>(qMin<qint64>(100, progress.bytesProcessed * 100 / progress.totalBytes))
        : (progress.totalFiles > 0 ? static_cast<int>(progress.filesCopied * 100 / progress.totalFiles) : 0);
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

    // Files left alone because the destination already had them are NOT errors: they are counted apart.
    const qint64 skipped = qMax<qint64>(0, result.filesCopied - result.completedPairs.size());
    const QString status = result.wasCancelled ? tr("Cancelado")
                           : !result.errors.isEmpty() ? tr("Terminado con errores")
                           : skipped > 0 ? tr("Completado (con omitidos)")
                                         : tr("Completado");
    m_currentFileBar->setValue(100);
    m_overallBar->setValue(100);
    setElidedText(m_currentFileLabel, status);
    const qint64 written = result.completedPairs.size();
    QString text = tr("%1: %2 de %3 archivos copiados (%4)")
                       .arg(status)
                       .arg(written)
                       .arg(result.totalFiles)
                       .arg(formatBytes(result.bytesCopied));
    // A Skip-policy conflict writes nothing (and a move leaves the source in place) -- say so, otherwise
    // "Completado 1/1" looks like the file was moved. Neutral wording: it is a choice, not a failure.
    if (skipped > 0 && !result.wasCancelled)
        text += QStringLiteral("\n")
                + tr("%1 omitido(s): ya existían en el destino (el origen no se tocó). Para reemplazarlos o conservar ambos, "
                     "elige otra opción arriba, en \"Si el archivo ya existe\", y vuelve a copiar.")
                      .arg(skipped);
    if (!result.errors.isEmpty()) {
        // Real failures, with the (first) reason right in the row rather than only in a tooltip nobody hovers.
        text += QStringLiteral("\n") + tr("%1 con error. Primer motivo: %2").arg(result.errors.size()).arg(result.errors.first().message);
    }
    m_statusLabel->setText(text);
    m_statusLabel->setWordWrap(skipped > 0 || !result.errors.isEmpty());

    m_pairs = result.completedPairs;
    if (m_canVerify && !result.wasCancelled && !m_pairs.isEmpty() && !m_verifyButton) {
        m_verifyButton = new QPushButton(tr("Verificar copia"), this);
        m_verifyButton->setToolTip(tr("Compara byte a byte cada archivo copiado con su original para comprobar que no se corrompió."));
        connect(m_verifyButton, &QPushButton::clicked, this, &TransferRowWidget::startVerify);
        m_buttonRow->insertWidget(1, m_verifyButton);
    }

    // Skipped or failed files: offer to run the same operation again with another policy, right here.
    if (m_retry && !result.wasCancelled && (skipped > 0 || !result.errors.isEmpty()) && !m_retryButton) {
        m_retryButton = new QToolButton(this);
        m_retryButton->setText(tr("Reintentar"));
        m_retryButton->setPopupMode(QToolButton::InstantPopup);
        m_retryButton->setToolTip(tr("Repite la operación con otra opción para los archivos que ya existían o fallaron."));
        auto* menu = new QMenu(m_retryButton);
        const auto addPolicy = [this, menu](const QString& label, operations::OverwritePolicy policy) {
            menu->addAction(label, this, [this, policy]() {
                m_retryButton->setEnabled(false);
                m_retry(policy);
            });
        };
        addPolicy(tr("Sobrescribir solo si el origen es más nuevo"), operations::OverwritePolicy::OverwriteIfNewer);
        addPolicy(tr("Conservar ambos (renombrar)"), operations::OverwritePolicy::Rename);
        addPolicy(tr("Sobrescribir todos"), operations::OverwritePolicy::Overwrite);
        m_retryButton->setMenu(menu);
        m_buttonRow->insertWidget(1, m_retryButton);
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

    auto* policyRow = new QHBoxLayout;
    policyRow->addWidget(new QLabel(tr("Si el archivo ya existe:"), this));
    m_policyCombo = new QComboBox(this);
    // Same order and meaning as the combo in Opciones (index == AppSettings::copyOverwritePolicy()).
    m_policyCombo->addItem(tr("Saltar (no sobrescribir)"));
    m_policyCombo->addItem(tr("Sobrescribir"));
    m_policyCombo->addItem(tr("Renombrar (mantener ambos)"));
    m_policyCombo->addItem(tr("Sobrescribir solo si el origen es más nuevo"));
    m_policyCombo->addItem(tr("Preguntar (mostrar comparación)"));
    m_policyCombo->setToolTip(tr("Vale para las próximas copias y movimientos; los que ya están en marcha conservan la suya."));
    connect(m_policyCombo, &QComboBox::activated, this, &TransferQueueDialog::overwritePolicyChanged);
    policyRow->addWidget(m_policyCombo, 1);

    auto* scrollArea = new QScrollArea(this);
    scrollArea->setWidgetResizable(true);
    auto* rowsContainer = new QWidget(scrollArea);
    m_rowsLayout = new QVBoxLayout(rowsContainer);
    m_rowsLayout->addStretch(1);
    scrollArea->setWidget(rowsContainer);

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(speedRow);
    layout->addLayout(policyRow);
    layout->addWidget(scrollArea, 1);
}

void TransferQueueDialog::setOverwritePolicy(int policy) {
    const QSignalBlocker blocker(m_policyCombo);
    m_policyCombo->setCurrentIndex(qBound(0, policy, m_policyCombo->count() - 1));
}

void TransferQueueDialog::enqueue(CopyJob* job, const QString& description,
                                  std::function<void(operations::OverwritePolicy)> retry, bool canVerify) {
    auto* row = new TransferRowWidget(job, description, this);
    row->setCanVerify(canVerify);
    row->setRetryHandler(std::move(retry));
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
