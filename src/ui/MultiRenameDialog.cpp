// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/MultiRenameDialog.h"
#include "ui/HelpDialog.h"

#include "filesystem/NameTransforms.h"
#include "filesystem/PathSafety.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QRegularExpression>
#include <QSet>
#include <QTimer>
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
    setMinimumSize(600, 620);
    resize(780, 760);
    setSizeGripEnabled(true); // resizable: a longer preview list is easier to check

    m_regexCheck = new QCheckBox(tr("Usar expresión regular (avanzado; \\1, \\2... en «Reemplazar con»)"), this);
    m_tidyCheck = new QCheckBox(tr("Limpiar: «_» y «.» pasan a espacio, sin espacios dobles ni en los extremos"), this);
    m_accentsCheck = new QCheckBox(tr("Quitar acentos y tildes (é → e, ñ → n)"), this);
    m_caseCombo = new QComboBox(this);
    m_caseCombo->addItem(tr("Sin cambios"), static_cast<int>(filesystem::CaseMode::Keep));
    m_caseCombo->addItem(tr("MAYÚSCULAS"), static_cast<int>(filesystem::CaseMode::Upper));
    m_caseCombo->addItem(tr("minúsculas"), static_cast<int>(filesystem::CaseMode::Lower));
    m_caseCombo->addItem(tr("Primera Letra De Cada Palabra"), static_cast<int>(filesystem::CaseMode::Title));
    m_caseCombo->addItem(tr("Solo la primera mayúscula"), static_cast<int>(filesystem::CaseMode::Sentence));
    m_dateCombo = new QComboBox(this);
    m_dateCombo->addItem(tr("No agregar"));
    m_dateCombo->addItem(tr("Al inicio (AAAA-MM-DD nombre)"));
    m_dateCombo->addItem(tr("Al final (nombre AAAA-MM-DD)"));
    m_dateCombo->setToolTip(tr("Agrega la fecha de modificación del archivo al nombre."));

    m_findEdit = new QLineEdit(this);
    m_replaceEdit = new QLineEdit(this);
    m_templateEdit = new QLineEdit(this);
    m_templateEdit->setPlaceholderText(QStringLiteral("[Pista] - [Artista] - [Título]"));
    m_templateEdit->setToolTip(tr("Para música MP3: arma el nombre con las etiquetas del archivo. Se pueden usar [Pista], "
                                  "[Artista], [Título], [Álbum] y [Año]. Los archivos sin esa etiqueta no se tocan."));
    m_numberCheck = new QCheckBox(tr("Agregar numeración secuencial"), this);
    m_startNumberSpin = new QSpinBox(this);
    m_startNumberSpin->setRange(0, 999999);
    m_digitsSpin = new QSpinBox(this);
    m_digitsSpin->setRange(1, 8);
    m_digitsSpin->setValue(3);

    m_previewTimer = new QTimer(this);
    m_previewTimer->setSingleShot(true);
    m_previewTimer->setInterval(150);
    connect(m_previewTimer, &QTimer::timeout, this, &MultiRenameDialog::updatePreview);
    for (QLineEdit* edit : { m_findEdit, m_replaceEdit, m_templateEdit })
        connect(edit, &QLineEdit::textChanged, this, [this]() { m_previewTimer->start(); });
    for (QCheckBox* box : { m_regexCheck, m_tidyCheck, m_accentsCheck, m_numberCheck })
        connect(box, &QCheckBox::toggled, this, &MultiRenameDialog::updatePreview);
    for (QComboBox* combo : { m_caseCombo, m_dateCombo })
        connect(combo, &QComboBox::currentIndexChanged, this, &MultiRenameDialog::updatePreview);
    connect(m_startNumberSpin, &QSpinBox::valueChanged, this, &MultiRenameDialog::updatePreview);
    connect(m_digitsSpin, &QSpinBox::valueChanged, this, &MultiRenameDialog::updatePreview);

    auto* form = new QFormLayout;
    form->addRow(tr("Plantilla con etiquetas MP3 (opcional):"), m_templateEdit);
    form->addRow(tr("Buscar (texto, opcional):"), m_findEdit);
    form->addRow(tr("Reemplazar con:"), m_replaceEdit);
    form->addRow(m_regexCheck);
    form->addRow(m_tidyCheck);
    form->addRow(m_accentsCheck);
    form->addRow(tr("Mayúsculas / minúsculas:"), m_caseCombo);
    form->addRow(tr("Fecha de modificación:"), m_dateCombo);
    form->addRow(m_numberCheck);
    form->addRow(tr("Empezar en:"), m_startNumberSpin);
    form->addRow(tr("Dígitos:"), m_digitsSpin);

    m_preview = new QListWidget(this);
    // Names already in the folder: a new name that lands on one of them (that is not itself being renamed) is a clash.
    for (const QString& name : QDir(m_directory).entryList(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot))
        m_existingNames.insert(name.toLower());
    for (const QString& name : std::as_const(m_fileNames))
        m_selectedNames.insert(name.toLower());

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

const filesystem::AudioTags& MultiRenameDialog::tagsOf(const QString& fileName) const {
    auto it = m_tagCache.find(fileName);
    if (it == m_tagCache.end())
        it = m_tagCache.insert(fileName, filesystem::readAudioTags(QDir(m_directory).filePath(fileName)));
    return it.value();
}

bool MultiRenameDialog::lacksTags(const QString& fileName) const {
    if (m_templateEdit->text().trimmed().isEmpty())
        return false;
    bool missing = false;
    filesystem::applyNameTemplate(m_templateEdit->text(), tagsOf(fileName), &missing);
    return missing;
}

QString MultiRenameDialog::buildNewName(const QString& originalName, int index) const {
    const QFileInfo info(originalName);
    QString base = info.completeBaseName();
    const QString ext = info.suffix();

    // Tag template first (a file lacking a tag needed by the template keeps its name), then the
    // find/replace and the numbering work on top of the result.
    const QString pattern = m_templateEdit->text().trimmed();
    if (!pattern.isEmpty() && !lacksTags(originalName))
        base = filesystem::applyNameTemplate(pattern, tagsOf(originalName));

    const QString find = m_findEdit->text();
    if (!find.isEmpty()) {
        if (m_regexCheck->isChecked()) {
            if (m_regexSource != find) {
                m_regex = QRegularExpression(find);
                m_regexSource = find;
            }
            if (m_regex.isValid())
                base.replace(m_regex, m_replaceEdit->text());
        } else {
            base.replace(find, m_replaceEdit->text());
        }
    }

    if (m_tidyCheck->isChecked())
        base = filesystem::tidyName(base);
    if (m_accentsCheck->isChecked())
        base = filesystem::stripAccents(base);
    base = filesystem::applyCase(base, static_cast<filesystem::CaseMode>(m_caseCombo->currentData().toInt()));

    if (m_dateCombo->currentIndex() > 0) {
        auto it = m_dateCache.find(originalName);
        if (it == m_dateCache.end())
            it = m_dateCache.insert(originalName, QFileInfo(QDir(m_directory).filePath(originalName)).lastModified().toString(QStringLiteral("yyyy-MM-dd")));
        const QString& date = it.value();
        base = m_dateCombo->currentIndex() == 1 ? date + QLatin1Char(' ') + base : base + QLatin1Char(' ') + date;
    }

    if (m_numberCheck->isChecked()) {
        const QString number = QStringLiteral("%1").arg(m_startNumberSpin->value() + index, m_digitsSpin->value(),
                                                          10, QLatin1Char('0'));
        base += QStringLiteral("_%1").arg(number);
    }

    return ext.isEmpty() ? base : QStringLiteral("%1.%2").arg(base, ext);
}

void MultiRenameDialog::updatePreview() {
    m_preview->clear();
    QSet<QString> seen;
    for (int i = 0; i < m_fileNames.size(); ++i) {
        const QString newName = buildNewName(m_fileNames[i], i);
        QString reason = newName == m_fileNames[i] ? QString() : filesystem::invalidNameReason(newName);
        if (reason.isEmpty() && seen.contains(newName.toLower()))
            reason = tr("otro archivo ya queda con ese nombre");
        if (reason.isEmpty() && newName != m_fileNames[i] && newName.compare(m_fileNames[i], Qt::CaseInsensitive) != 0
            && m_existingNames.contains(newName.toLower()) && !m_selectedNames.contains(newName.toLower()))
            reason = tr("ya existe un archivo con ese nombre");
        seen.insert(newName.toLower());
        const bool noTags = lacksTags(m_fileNames[i]);
        QString text = QStringLiteral("%1  →  %2").arg(m_fileNames[i], newName);
        if (!reason.isEmpty())
            text = tr("%1  →  %2 (no válido: %3)").arg(m_fileNames[i], newName, reason);
        else if (noTags)
            text = tr("%1  (sin las etiquetas necesarias: no se cambia)").arg(m_fileNames[i]);
        auto* item = new QListWidgetItem(text);
        if (!reason.isEmpty())
            item->setForeground(Qt::red);
        else if (noTags)
            item->setForeground(Qt::gray);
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
        if (const QString reason = filesystem::invalidNameReason(newName); !reason.isEmpty()) {
            failures.append(tr("%1 (el resultado \"%2\" no es válido: %3)").arg(m_fileNames[i], newName, reason));
            continue;
        }

        const QString oldPath = dir.filePath(m_fileNames[i]);
        const QString newPath = dir.filePath(newName);
        if (const QString reason = filesystem::protectedPathReason(oldPath); !reason.isEmpty()) {
            failures.append(tr("%1 (%2)").arg(m_fileNames[i], reason));
            continue;
        }
        // A change of letter case only ("a.txt" -> "A.txt") is the same file on Windows, not a clash.
        const bool sameFile = oldPath.compare(newPath, Qt::CaseInsensitive) == 0;
        if (!sameFile && QFile::exists(newPath)) {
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
