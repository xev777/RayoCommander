// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/OptionsDialog.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QSpinBox>
#include <QVBoxLayout>

namespace rc::ui {

OptionsDialog::OptionsDialog(settings::AppSettings& settings, QWidget* parent)
    : QDialog(parent), m_settings(settings) {
    setWindowTitle(tr("Opciones"));

    m_threadCountSpin = new QSpinBox(this);
    m_threadCountSpin->setRange(0, 256);
    m_threadCountSpin->setSpecialValueText(tr("Automático"));
    m_threadCountSpin->setValue(m_settings.copyThreadCount());
    m_threadCountSpin->setToolTip(
        tr("Cuántos archivos copia F5 en paralelo. \"Automático\" ajusta según los núcleos "
           "del procesador (recomendado). Un número muy alto en discos mecánicos (HDD) puede "
           "ser contraproducente; en SSD/NVMe o redes, más hilos suele acelerar la copia de "
           "muchos archivos pequeños."));

    m_overwriteCombo = new QComboBox(this);
    // Order matches operations::OverwritePolicy's underlying int values.
    m_overwriteCombo->addItem(tr("Saltar (no sobrescribir)"));
    m_overwriteCombo->addItem(tr("Sobrescribir"));
    m_overwriteCombo->addItem(tr("Renombrar (mantener ambos)"));
    m_overwriteCombo->setCurrentIndex(m_settings.copyOverwritePolicy());
    m_overwriteCombo->setToolTip(
        tr("Qué hacer con F5 cuando un archivo ya existe en el destino. Se aplica a toda la "
           "operación; no se pregunta archivo por archivo."));

    m_themeCombo = new QComboBox(this);
    // Order matches the id strings AppSettings::themeId()/setThemeId() use.
    m_themeCombo->addItem(tr("Clásico (retro DOS)"), QStringLiteral("classic"));
    m_themeCombo->addItem(tr("Oscuro"), QStringLiteral("dark"));
    m_themeCombo->addItem(tr("Claro"), QStringLiteral("light"));
    m_themeCombo->setCurrentIndex(m_themeCombo->findData(m_settings.themeId()));

    auto* form = new QFormLayout;
    form->addRow(tr("Hilos de copia (F5):"), m_threadCountSpin);
    form->addRow(tr("Si el archivo ya existe:"), m_overwriteCombo);
    form->addRow(tr("Tema:"), m_themeCombo);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, [this]() {
        save();
        accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addWidget(buttons);
}

void OptionsDialog::save() {
    m_settings.setCopyThreadCount(m_threadCountSpin->value());
    m_settings.setCopyOverwritePolicy(m_overwriteCombo->currentIndex());

    const QString newThemeId = m_themeCombo->currentData().toString();
    if (newThemeId != m_settings.themeId()) {
        m_settings.setThemeId(newThemeId);
        emit themeChanged(newThemeId);
    }
}

} // namespace rc::ui
