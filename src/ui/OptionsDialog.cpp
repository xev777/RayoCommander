// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/OptionsDialog.h"
#include "ui/HelpDialog.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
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
    m_overwriteCombo->addItem(tr("Sobrescribir solo si el origen es más nuevo"));
    m_overwriteCombo->addItem(tr("Preguntar (mostrar comparación)"));
    m_overwriteCombo->setCurrentIndex(m_settings.copyOverwritePolicy());
    m_overwriteCombo->setToolTip(
        tr("Qué hacer con F5/F6 cuando un archivo ya existe en el destino. \"Preguntar\" abre una "
           "ventana que compara tamaño y fecha de cada conflicto y te deja elegir para toda la operación."));

    m_themeCombo = new QComboBox(this);
    // Order matches the id strings AppSettings::themeId()/setThemeId() use.
    m_themeCombo->addItem(tr("Automático (según el sistema)"), QStringLiteral("auto"));
    m_themeCombo->addItem(tr("Clásico (retro DOS)"), QStringLiteral("classic"));
    m_themeCombo->addItem(tr("Oscuro"), QStringLiteral("dark"));
    m_themeCombo->addItem(tr("Gris (intermedio)"), QStringLiteral("gray"));
    m_themeCombo->addItem(tr("Claro (estilo Windows)"), QStringLiteral("light"));
    m_themeCombo->setToolTip(
        tr("\"Automático\" sigue el modo claro/oscuro de Windows, macOS o Linux, y cambia solo "
           "si lo cambias en el sistema mientras la app está abierta."));
    m_themeCombo->setCurrentIndex(m_themeCombo->findData(m_settings.themeId()));

    m_languageCombo = new QComboBox(this);
    populateLanguageCombo();
    auto* loadPackButton = new QPushButton(tr("Cargar paquete de idioma..."), this);
    loadPackButton->setToolTip(
        tr("Instala un archivo .qm (paquete de idioma de Qt) adicional, sin necesidad de "
           "recompilar la aplicación."));
    connect(loadPackButton, &QPushButton::clicked, this, &OptionsDialog::loadLanguagePack);
    auto* languageRow = new QHBoxLayout;
    languageRow->addWidget(m_languageCombo, 1);
    languageRow->addWidget(loadPackButton);

    m_compressionLevelSpin = new QSpinBox(this);
    m_compressionLevelSpin->setRange(0, 9);
    m_compressionLevelSpin->setValue(m_settings.compressionLevel());
    m_compressionLevelSpin->setToolTip(
        tr("Nivel de compresión para \"Comprimir a ZIP...\": 0 solo almacena (más rápido, sin "
           "comprimir), 9 comprime al máximo (más lento)."));

    m_showHiddenCheck = new QCheckBox(tr("Mostrar archivos y carpetas ocultos"), this);
    m_showHiddenCheck->setChecked(m_settings.showHiddenFiles());
    m_showHiddenCheck->setToolTip(
        tr("Incluye en los paneles los archivos/carpetas con el atributo oculto de Windows (o que "
           "empiezan con \".\" en Linux/macOS). Los archivos de sistema protegidos siguen "
           "distinguiéndose por color aunque estén visibles."));

    m_restoreSessionCheck = new QCheckBox(tr("Restaurar pestañas y carpetas al iniciar"), this);
    m_restoreSessionCheck->setChecked(m_settings.restoreSession());
    m_compactPanelsCheck = new QCheckBox(tr("Modo compacto (letra pequeña)"), this);
    m_compactPanelsCheck->setChecked(m_settings.compactPanels());
    m_compactPanelsCheck->setToolTip(
        tr("Reduce el tamaño de letra y el alto de fila en los paneles para que quepa más "
           "información en pantalla."));

    auto* form = new QFormLayout;
    form->addRow(tr("Hilos de copia (F5):"), m_threadCountSpin);
    form->addRow(tr("Si el archivo ya existe:"), m_overwriteCombo);
    form->addRow(tr("Tema:"), m_themeCombo);
    form->addRow(tr("Idioma:"), languageRow);
    form->addRow(tr("Nivel de compresión ZIP:"), m_compressionLevelSpin);
    form->addRow(QString(), m_showHiddenCheck);
    form->addRow(QString(), m_compactPanelsCheck);
    form->addRow(QString(), m_restoreSessionCheck);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->addButton(HelpDialog::addHelpButton(this, QStringLiteral("settings")), QDialogButtonBox::HelpRole);
    connect(buttons, &QDialogButtonBox::accepted, this, [this]() {
        save();
        accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addWidget(buttons);

    setFixedSize(sizeHint());
}

void OptionsDialog::populateLanguageCombo() {
    m_languageCombo->clear();
    m_languageCombo->addItem(tr("Español"), QStringLiteral("es"));
    m_languageCombo->addItem(tr("English"), QStringLiteral("en"));
    for (const auto& pack : m_settings.languagePacks())
        m_languageCombo->addItem(pack.label, pack.qmPath);

    const int index = m_languageCombo->findData(m_settings.languageId());
    m_languageCombo->setCurrentIndex(index >= 0 ? index : 0);
}

void OptionsDialog::loadLanguagePack() {
    const QString path =
        QFileDialog::getOpenFileName(this, tr("Cargar paquete de idioma"), QString(), tr("Paquetes de idioma (*.qm)"));
    if (path.isEmpty())
        return;

    bool ok = false;
    QString label = QInputDialog::getText(this, tr("Cargar paquete de idioma"), tr("Nombre para mostrar:"),
                                           QLineEdit::Normal, QFileInfo(path).completeBaseName(), &ok);
    if (!ok || label.trimmed().isEmpty())
        return;

    m_settings.addLanguagePack({ label, path });
    populateLanguageCombo();
    m_languageCombo->setCurrentIndex(m_languageCombo->findData(path));
}

void OptionsDialog::save() {
    m_settings.setCopyThreadCount(m_threadCountSpin->value());
    m_settings.setCopyOverwritePolicy(m_overwriteCombo->currentIndex());
    m_settings.setCompressionLevel(m_compressionLevelSpin->value());

    const QString newThemeId = m_themeCombo->currentData().toString();
    if (newThemeId != m_settings.themeId()) {
        m_settings.setThemeId(newThemeId);
        emit themeChanged(newThemeId);
    }

    const QString newLanguageId = m_languageCombo->currentData().toString();
    if (newLanguageId != m_settings.languageId()) {
        m_settings.setLanguageId(newLanguageId);
        emit languageChanged(newLanguageId);
    }

    if (m_showHiddenCheck->isChecked() != m_settings.showHiddenFiles()) {
        m_settings.setShowHiddenFiles(m_showHiddenCheck->isChecked());
        emit showHiddenFilesChanged(m_showHiddenCheck->isChecked());
    }

    m_settings.setRestoreSession(m_restoreSessionCheck->isChecked());
    if (m_compactPanelsCheck->isChecked() != m_settings.compactPanels()) {
        m_settings.setCompactPanels(m_compactPanelsCheck->isChecked());
        emit compactPanelsChanged(m_compactPanelsCheck->isChecked());
    }
}

} // namespace rc::ui
