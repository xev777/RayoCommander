// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/PropertiesDialog.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QVBoxLayout>

#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif

namespace rc::ui {

namespace {

QString formatSize(qint64 bytes) {
    return QLocale().formattedDataSize(bytes);
}

} // namespace

PropertiesDialog::PropertiesDialog(QString path, QWidget* parent) : QDialog(parent), m_path(std::move(path)) {
    const QFileInfo info(m_path);
    setWindowTitle(tr("Propiedades: %1").arg(info.fileName()));

    m_nameEdit = new QLineEdit(info.fileName(), this);

    // Elided (full path as a tooltip) rather than shown in full: an unbounded-length
    // QLabel in a QFormLayout field column otherwise just keeps stretching the dialog
    // wider for a deeply nested path, instead of the dialog staying a fixed, predictable
    // size -- the same class of layout problem as SearchDialog's "search from" label.
    auto* locationLabel = new QLabel(this);
    locationLabel->setText(fontMetrics().elidedText(info.absolutePath(), Qt::ElideMiddle, 320));
    locationLabel->setToolTip(info.absolutePath());

    auto* infoForm = new QFormLayout;
    infoForm->addRow(tr("Nombre:"), m_nameEdit);
    infoForm->addRow(tr("Ubicación:"), locationLabel);
    infoForm->addRow(tr("Tipo:"), new QLabel(info.isDir() ? tr("Carpeta") : tr("Archivo"), this));
    if (!info.isDir())
        infoForm->addRow(tr("Tamaño:"), new QLabel(formatSize(info.size()), this));
    const QLocale locale;
    infoForm->addRow(tr("Creado:"), new QLabel(locale.toString(info.birthTime(), QLocale::ShortFormat), this));
    infoForm->addRow(tr("Modificado:"),
                      new QLabel(locale.toString(info.lastModified(), QLocale::ShortFormat), this));
    infoForm->addRow(tr("Accedido:"), new QLabel(locale.toString(info.lastRead(), QLocale::ShortFormat), this));

    auto* attributesBox = new QGroupBox(tr("Atributos"), this);
    auto* attributesLayout = new QGridLayout(attributesBox);

#ifdef Q_OS_WIN
    const DWORD attrs = GetFileAttributesW(reinterpret_cast<LPCWSTR>(info.absoluteFilePath().utf16()));
    const bool valid = attrs != INVALID_FILE_ATTRIBUTES;

    m_readOnlyCheck = new QCheckBox(tr("Solo lectura"), this);
    m_hiddenCheck = new QCheckBox(tr("Oculto"), this);
    m_systemCheck = new QCheckBox(tr("Sistema"), this);
    m_readOnlyCheck->setChecked(valid && (attrs & FILE_ATTRIBUTE_READONLY));
    m_hiddenCheck->setChecked(valid && (attrs & FILE_ATTRIBUTE_HIDDEN));
    m_systemCheck->setChecked(valid && (attrs & FILE_ATTRIBUTE_SYSTEM));
    attributesLayout->addWidget(m_readOnlyCheck, 0, 0);
    attributesLayout->addWidget(m_hiddenCheck, 0, 1);
    attributesLayout->addWidget(m_systemCheck, 0, 2);
#else
    const QFile::Permissions perms = info.permissions();

    m_ownerRead = new QCheckBox(tr("Lectura"), this);
    m_ownerWrite = new QCheckBox(tr("Escritura"), this);
    m_ownerExec = new QCheckBox(tr("Ejecución"), this);
    m_groupRead = new QCheckBox(tr("Lectura"), this);
    m_groupWrite = new QCheckBox(tr("Escritura"), this);
    m_groupExec = new QCheckBox(tr("Ejecución"), this);
    m_otherRead = new QCheckBox(tr("Lectura"), this);
    m_otherWrite = new QCheckBox(tr("Escritura"), this);
    m_otherExec = new QCheckBox(tr("Ejecución"), this);

    m_ownerRead->setChecked(perms & QFile::ReadOwner);
    m_ownerWrite->setChecked(perms & QFile::WriteOwner);
    m_ownerExec->setChecked(perms & QFile::ExeOwner);
    m_groupRead->setChecked(perms & QFile::ReadGroup);
    m_groupWrite->setChecked(perms & QFile::WriteGroup);
    m_groupExec->setChecked(perms & QFile::ExeGroup);
    m_otherRead->setChecked(perms & QFile::ReadOther);
    m_otherWrite->setChecked(perms & QFile::WriteOther);
    m_otherExec->setChecked(perms & QFile::ExeOther);

    attributesLayout->addWidget(new QLabel(QString(), this), 0, 0);
    attributesLayout->addWidget(new QLabel(tr("Lectura"), this), 0, 1);
    attributesLayout->addWidget(new QLabel(tr("Escritura"), this), 0, 2);
    attributesLayout->addWidget(new QLabel(tr("Ejecución"), this), 0, 3);
    attributesLayout->addWidget(new QLabel(tr("Propietario"), this), 1, 0);
    attributesLayout->addWidget(m_ownerRead, 1, 1);
    attributesLayout->addWidget(m_ownerWrite, 1, 2);
    attributesLayout->addWidget(m_ownerExec, 1, 3);
    attributesLayout->addWidget(new QLabel(tr("Grupo"), this), 2, 0);
    attributesLayout->addWidget(m_groupRead, 2, 1);
    attributesLayout->addWidget(m_groupWrite, 2, 2);
    attributesLayout->addWidget(m_groupExec, 2, 3);
    attributesLayout->addWidget(new QLabel(tr("Otros"), this), 3, 0);
    attributesLayout->addWidget(m_otherRead, 3, 1);
    attributesLayout->addWidget(m_otherWrite, 3, 2);
    attributesLayout->addWidget(m_otherExec, 3, 3);
#endif

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, [this]() {
        save();
        accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(infoForm);
    layout->addWidget(attributesBox);
    layout->addWidget(buttons);

    setFixedSize(480, 420);
}

void PropertiesDialog::save() {
    const QFileInfo info(m_path);
    const QString newName = m_nameEdit->text().trimmed();
    QString currentPath = m_path;

    if (!newName.isEmpty() && newName != info.fileName()) {
        // "Nombre" renames in place -- it must never double as a way to relocate the
        // file to an arbitrary path (e.g. typing "../../elsewhere/x"). F6 Move already
        // covers intentionally relocating a file; this field shouldn't do it by accident.
        if (newName.contains(QLatin1Char('/')) || newName.contains(QLatin1Char('\\'))) {
            QMessageBox::warning(this, tr("Propiedades"),
                                  tr("El nombre no puede contener \"/\" ni \"\\\". Para mover el archivo, usa F6."));
        } else {
            const QString newPath = QDir(info.absolutePath()).filePath(newName);
            if (!QFile::rename(currentPath, newPath)) {
                QMessageBox::warning(this, tr("Propiedades"), tr("No se pudo renombrar a \"%1\".").arg(newName));
            } else {
                m_renamedFrom = currentPath;
                m_renamedTo = newPath;
                currentPath = newPath;
            }
        }
    }

#ifdef Q_OS_WIN
    DWORD attrs = GetFileAttributesW(reinterpret_cast<LPCWSTR>(currentPath.utf16()));
    if (attrs != INVALID_FILE_ATTRIBUTES) {
        auto setBit = [&attrs](bool on, DWORD bit) { attrs = on ? (attrs | bit) : (attrs & ~bit); };
        setBit(m_readOnlyCheck->isChecked(), FILE_ATTRIBUTE_READONLY);
        setBit(m_hiddenCheck->isChecked(), FILE_ATTRIBUTE_HIDDEN);
        setBit(m_systemCheck->isChecked(), FILE_ATTRIBUTE_SYSTEM);
        SetFileAttributesW(reinterpret_cast<LPCWSTR>(currentPath.utf16()), attrs);
    }
#else
    QFile::Permissions perms;
    perms.setFlag(QFile::ReadOwner, m_ownerRead->isChecked());
    perms.setFlag(QFile::WriteOwner, m_ownerWrite->isChecked());
    perms.setFlag(QFile::ExeOwner, m_ownerExec->isChecked());
    perms.setFlag(QFile::ReadGroup, m_groupRead->isChecked());
    perms.setFlag(QFile::WriteGroup, m_groupWrite->isChecked());
    perms.setFlag(QFile::ExeGroup, m_groupExec->isChecked());
    perms.setFlag(QFile::ReadOther, m_otherRead->isChecked());
    perms.setFlag(QFile::WriteOther, m_otherWrite->isChecked());
    perms.setFlag(QFile::ExeOther, m_otherExec->isChecked());
    QFile::setPermissions(currentPath, perms);
#endif
}

} // namespace rc::ui
