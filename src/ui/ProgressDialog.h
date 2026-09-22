// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "operations/CopyProgress.h"

#include <QDialog>

class QLabel;
class QListWidget;
class QProgressBar;
class QPushButton;

namespace rc::ui {

/// Non-modal (shown via show(), not exec()) so the UI event loop keeps pumping while a
/// CopyJob runs. Two bars, matching Norton Commander's classic copy dialog: one for the
/// file(s) currently being written, one for the operation as a whole.
class ProgressDialog : public QDialog {
    Q_OBJECT
public:
    explicit ProgressDialog(QWidget* parent = nullptr);

public slots:
    void onProgress(const rc::operations::CopyProgress& progress);
    void onFileFailed(const rc::operations::CopyError& error);
    void onFinished(const rc::operations::CopyResult& result);

signals:
    void cancelRequested();

private:
    QLabel* m_currentFileLabel;
    QProgressBar* m_currentFileBar;
    QLabel* m_overallLabel;
    QProgressBar* m_overallBar;
    QListWidget* m_errorList;
    QPushButton* m_cancelButton;
};

} // namespace rc::ui
