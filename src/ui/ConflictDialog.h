// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "operations/ConflictScan.h"
#include "operations/CopyOptions.h"

#include <QDialog>

class QLabel;

namespace rc::ui {

/// "Ya existe": lists every file the transfer would collide with, side by side (size and
/// modification date of the incoming file vs. the one already there, plus which is newer),
/// and lets the user pick one resolution for the whole operation.
class ConflictDialog : public QDialog {
    Q_OBJECT
public:
    ConflictDialog(const QVector<operations::Conflict>& conflicts, bool truncated, bool isMove,
                   QWidget* parent = nullptr);

    /// Valid after exec() returns Accepted.
    operations::OverwritePolicy chosenPolicy() const { return m_policy; }

private:
    operations::OverwritePolicy m_policy = operations::OverwritePolicy::Skip;
};

} // namespace rc::ui
