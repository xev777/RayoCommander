// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/ProgressDialog.h"

#include <QLabel>
#include <QListWidget>
#include <QProgressBar>
#include <QPushButton>
#include <QVBoxLayout>

namespace rc::ui {

using namespace rc::operations;

ProgressDialog::ProgressDialog(QWidget* parent) : QDialog(parent) {
    setWindowTitle(tr("Copiando..."));
    setModal(false);
    // Fixed, not just an initial resize(): without this, a long file name/path in
    // m_currentFileLabel or m_overallLabel grows the label's sizeHint, and the layout
    // then grows the whole dialog to fit -- visibly resizing mid-copy instead of staying
    // put. Long text is elided to fit instead (see setElidedText() below).
    setFixedSize(480, 260);

    m_currentFileLabel = new QLabel(this);
    m_currentFileBar = new QProgressBar(this);
    m_currentFileBar->setRange(0, 100);

    m_overallLabel = new QLabel(this);
    m_overallBar = new QProgressBar(this);
    m_overallBar->setRange(0, 100);

    m_errorList = new QListWidget(this);
    m_errorList->setVisible(false);
    m_cancelButton = new QPushButton(tr("Cancelar"), this);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(m_currentFileLabel);
    layout->addWidget(m_currentFileBar);
    layout->addSpacing(8);
    layout->addWidget(m_overallLabel);
    layout->addWidget(m_overallBar);
    layout->addWidget(m_errorList, 1);
    layout->addWidget(m_cancelButton);

    connect(m_cancelButton, &QPushButton::clicked, this, &ProgressDialog::cancelRequested);
}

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

// Elides (with "...") instead of letting a long file name/path grow the label's
// sizeHint -- see the setFixedSize() rationale in the constructor.
void setElidedText(QLabel* label, const QString& text) {
    label->setText(label->fontMetrics().elidedText(text, Qt::ElideMiddle, label->width()));
    label->setToolTip(text);
}
} // namespace

void ProgressDialog::onProgress(const CopyProgress& progress) {
    const int filePercent = progress.currentFileTotalBytes > 0
        ? static_cast<int>(progress.currentFileBytesCopied * 100 / progress.currentFileTotalBytes)
        : 0;
    m_currentFileBar->setValue(filePercent);
    setElidedText(m_currentFileLabel,
                  tr("Archivo actual: %1 (%2/%3)")
                      .arg(progress.currentFile.isEmpty() ? tr("...") : progress.currentFile)
                      .arg(formatBytes(progress.currentFileBytesCopied))
                      .arg(formatBytes(progress.currentFileTotalBytes)));

    const int overallPercent =
        progress.totalFiles > 0 ? static_cast<int>(progress.filesCopied * 100 / progress.totalFiles) : 0;
    m_overallBar->setValue(overallPercent);
    setElidedText(m_overallLabel, tr("Total: %1/%2 archivos — %3/%4")
                                       .arg(progress.filesCopied)
                                       .arg(progress.totalFiles)
                                       .arg(formatBytes(progress.bytesCopied))
                                       .arg(formatBytes(progress.totalBytes)));
}

void ProgressDialog::onFileFailed(const CopyError& error) {
    m_errorList->setVisible(true);
    m_errorList->addItem(QStringLiteral("%1: %2").arg(error.path, error.message));
}

void ProgressDialog::onFinished(const CopyResult& result) {
    m_cancelButton->setText(tr("Cerrar"));
    disconnect(m_cancelButton, &QPushButton::clicked, this, &ProgressDialog::cancelRequested);
    connect(m_cancelButton, &QPushButton::clicked, this, &QDialog::accept);

    const QString status = result.wasCancelled ? tr("Cancelado") : tr("Completado");
    m_currentFileLabel->setText(status);
    m_currentFileBar->setValue(100);
    m_overallBar->setValue(100);
    setElidedText(m_overallLabel, tr("%1: %2/%3 archivos, %4%5")
                                       .arg(status)
                                       .arg(result.filesCopied)
                                       .arg(result.totalFiles)
                                       .arg(formatBytes(result.bytesCopied))
                                       .arg(result.errors.isEmpty()
                                                ? QString()
                                                : tr(" — %1 error(es)").arg(result.errors.size())));
}

} // namespace rc::ui
