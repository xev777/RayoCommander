// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "settings/AppSettings.h"

#include <QDialog>

class QSpinBox;

namespace rc::ui {

/// F9 → Opciones → Configuración. Currently just the copy engine's parallelism (the
/// one setting explicitly requested): 0 = automatic (same heuristic CopyOptions uses by
/// default), or a specific thread count to override it.
class OptionsDialog : public QDialog {
    Q_OBJECT
public:
    explicit OptionsDialog(settings::AppSettings& settings, QWidget* parent = nullptr);

private:
    void save();

    settings::AppSettings& m_settings;
    QSpinBox* m_threadCountSpin;
};

} // namespace rc::ui
