// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "settings/AppSettings.h"

#include <QDialog>

class QSpinBox;
class QComboBox;
class QCheckBox;

namespace rc::ui {

/// F9 → Opciones → Configuración: the copy engine's parallelism and its conflict
/// policy -- picked once per session here rather than prompted mid-copy (see the
/// rationale in operations::OverwritePolicy) -- plus the active theme, language, and
/// the F9 -> Archivos -> Comprimir a ZIP... compression level.
class OptionsDialog : public QDialog {
    Q_OBJECT
public:
    explicit OptionsDialog(settings::AppSettings& settings, QWidget* parent = nullptr);

signals:
    void themeChanged(const QString& themeId);
    void languageChanged(const QString& languageId);
    void showHiddenFilesChanged(bool show);
    void compactPanelsChanged(bool compact);

private:
    void save();
    void loadLanguagePack();
    void populateLanguageCombo();

    settings::AppSettings& m_settings;
    QSpinBox* m_threadCountSpin;
    QComboBox* m_overwriteCombo;
    QComboBox* m_themeCombo;
    QComboBox* m_languageCombo;
    QSpinBox* m_compressionLevelSpin;
    QCheckBox* m_showHiddenCheck;
    QCheckBox* m_compactPanelsCheck;
    QCheckBox* m_restoreSessionCheck;
};

} // namespace rc::ui
