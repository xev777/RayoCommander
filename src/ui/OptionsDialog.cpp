// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/OptionsDialog.h"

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

    auto* form = new QFormLayout;
    form->addRow(tr("Hilos de copia (F5):"), m_threadCountSpin);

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
}

} // namespace rc::ui
