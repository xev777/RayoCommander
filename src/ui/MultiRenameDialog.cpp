// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/MultiRenameDialog.h"
#include "ui/HelpDialog.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

namespace rc::ui {

MultiRenameDialog::MultiRenameDialog(QString directory, QStringList fileNames, QWidget* parent)
    : QDialog(parent), m_directory(std::move(directory)), m_fileNames(std::move(fileNames)) {
    setWindowTitle(tr("Renombrado múltiple (Ctrl+M)"));
    setFixedSize(520, 480);

    m_findEdit = new QLineEdit(this);
    m_replaceEdit = new QLineEdit(this);
    m_numberCheck = new QCheckBox(tr("Agregar numeración secuencial"), this);
    m_startNumberSpin = new QSpinBox(this);
    m_startNumberSpin->setRange(0, 999999);
    m_digitsSpin = new QSpinBox(this);
    m_digitsSpin->setRange(1, 8);
    m_digitsSpin->setValue(3);

    for (QLineEdit* edit : { m_findEdit, m_replaceEdit })
        connect(edit, &QLineEdit::textChanged, this, &MultiRenameDialog::updatePreview);
    connect(m_numberCheck, &QCheckBox::toggled, this, &MultiRenameDialog::updatePreview);
    connect(m_startNumberSpin, &QSpinBox::valueChanged, this, &MultiRenameDialog::updatePreview);
    connect(m_digitsSpin, &QSpinBox::valueChanged, this, &MultiRenameDialog::updatePreview);

    auto* form = new QFormLayout;
    form->addRow(tr("Buscar (texto, opcional):"), m_findEdit);
    form->addRow(tr("Reemplazar con:"), m_replaceEdit);
    form->addRow(m_numberCheck);
    form->addRow(tr("Empezar en:"), m_startNumberSpin);
    form->addRow(tr("Dígitos:"), m_digitsSpin);

    m_preview = new QListWidget(this);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("Renombrar"));
    buttons->addButton(HelpDialog::addHelpButton(this, QStringLiteral("rename")), QDialogButtonBox::HelpRole);
    connect(buttons, &QDialogButtonBox::accepted, this, [this]() {
        performRename();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addWidget(new QLabel(tr("Vista previa (%1 archivo(s)):").arg(m_fileNames.size()), this));
    layout->addWidget(m_preview, 1);
    layout->addWidget(buttons);

    updatePreview();
}

QString MultiRenameDialog::buildNewName(const QString& originalName, int index) const {
    const QFileInfo info(originalName);
    QString base = info.completeBaseName();
    const QString ext = info.suffix();

    const QString find = m_findEdit->text();
    if (!find.isEmpty())
        base.replace(find, m_replaceEdit->text());

    if (m_numberCheck->isChecked()) {
        const QString number = QStringLiteral("%1").arg(m_startNumberSpin->value() + index, m_digitsSpin->value(),
                                                          10, QLatin1Char('0'));
        base += QStringLiteral("_%1").arg(number);
    }

    return ext.isEmpty() ? base : QStringLiteral("%1.%2").arg(base, ext);
}

void MultiRenameDialog::updatePreview() {
    m_preview->clear();
    for (int i = 0; i < m_fileNames.size(); ++i) {
        const QString newName = buildNewName(m_fileNames[i], i);
        const bool invalid = newName.contains(QLatin1Char('/')) || newName.contains(QLatin1Char('\\'));
        auto* item =
            new QListWidgetItem(invalid ? tr("%1  →  %2 (no válido: no puede contener \"/\" ni \"\\\")")
                                               .arg(m_fileNames[i], newName)
                                         : QStringLiteral("%1  →  %2").arg(m_fileNames[i], newName));
        if (invalid)
            item->setForeground(Qt::red);
        m_preview->addItem(item);
    }
}

void MultiRenameDialog::performRename() {
    QDir dir(m_directory);
    int renamed = 0;
    QStringList failures;

    for (int i = 0; i < m_fileNames.size(); ++i) {
        const QString newName = buildNewName(m_fileNames[i], i);
        if (newName == m_fileNames[i])
            continue;

        // "Buscar/Reemplazar" text is user-supplied and ends up directly in the new
        // filename -- same rule PropertiesDialog's single-file rename already enforces:
        // a "/" or "\" here would turn Ctrl+M into a hidden move (or, with "..", one that
        // escapes this folder entirely) instead of a rename. F6 Move is the explicit,
        // visible way to relocate a file; this dialog only renames in place.
        if (newName.contains(QLatin1Char('/')) || newName.contains(QLatin1Char('\\'))) {
            failures.append(tr("%1 (el resultado \"%2\" no puede contener \"/\" ni \"\\\")")
                                 .arg(m_fileNames[i], newName));
            continue;
        }

        const QString oldPath = dir.filePath(m_fileNames[i]);
        const QString newPath = dir.filePath(newName);
        if (QFile::exists(newPath)) {
            failures.append(tr("%1 (ya existe %2)").arg(m_fileNames[i], newName));
            continue;
        }
        if (QFile::rename(oldPath, newPath)) {
            ++renamed;
            m_renamedPairs.push_back({ oldPath, newPath });
        } else {
            failures.append(m_fileNames[i]);
        }
    }

    QString message = tr("%1 archivo(s) renombrado(s).").arg(renamed);
    if (!failures.isEmpty())
        message += tr("\n\nNo se pudieron renombrar:\n%1").arg(failures.join(QLatin1Char('\n')));
    QMessageBox::information(this, tr("Renombrado múltiple"), message);

    accept();
}

} // namespace rc::ui
