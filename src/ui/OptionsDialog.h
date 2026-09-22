// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "settings/AppSettings.h"

#include <QDialog>

class QSpinBox;
class QComboBox;

namespace rc::ui {

/// F9 → Opciones → Configuración: the copy engine's parallelism and its conflict
/// policy -- picked once per session here rather than prompted mid-copy (see the
/// rationale in operations::OverwritePolicy) -- plus the active theme.
class OptionsDialog : public QDialog {
    Q_OBJECT
public:
    explicit OptionsDialog(settings::AppSettings& settings, QWidget* parent = nullptr);

signals:
    void themeChanged(const QString& themeId);

private:
    void save();

    settings::AppSettings& m_settings;
    QSpinBox* m_threadCountSpin;
    QComboBox* m_overwriteCombo;
    QComboBox* m_themeCombo;
};

} // namespace rc::ui
