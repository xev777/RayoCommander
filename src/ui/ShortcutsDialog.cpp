// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/ShortcutsDialog.h"

#include "ui/HelpDialog.h"

#include <QDialogButtonBox>
#include <QHash>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

namespace rc::ui {

namespace {

QString portable(const QKeySequence& sequence) {
    return sequence.toString(QKeySequence::PortableText);
}

/// A key with no modifier that types a character (letter, digit, Space...): the panels use those for
/// "type the first letters of a name to jump to it".
bool isBareTypingKey(const QKeySequence& sequence) {
    if (sequence.isEmpty())
        return false;
    const int key = sequence[0].toCombined();
    if (key & (Qt::CTRL | Qt::ALT | Qt::META))
        return false;
    const int plain = key & ~Qt::KeyboardModifierMask;
    return (plain >= Qt::Key_Space && plain <= Qt::Key_AsciiTilde);
}

} // namespace

ShortcutsDialog::ShortcutsDialog(const QVector<CommandPaletteEntry>& commands, const input::KeyRemap& current, QWidget* parent)
    : QDialog(parent) {
    setWindowTitle(tr("Atajos de teclado"));
    resize(560, 520);

    QHash<core::CommandId, QString> labels;
    for (const CommandPaletteEntry& entry : commands)
        labels.insert(entry.command, entry.label);

    auto* table = new QTableWidget(this);
    table->setColumnCount(3);
    table->setHorizontalHeaderLabels({tr("Comando"), tr("Original"), tr("Atajo")});
    table->horizontalHeader()->setStretchLastSection(true);
    table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    table->verticalHeader()->setVisible(false);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionMode(QAbstractItemView::NoSelection);

    for (const input::KeyBinding& binding : input::defaultBindings()) {
        const auto label = labels.constFind(binding.command);
        const auto remap = current.constFind(portable(binding.sequence));
        const QKeySequence effective = remap == current.constEnd()
                                           ? binding.sequence
                                           : QKeySequence(remap.value(), QKeySequence::PortableText);
        if (label == labels.constEnd()) {
            m_fixed.append({tr("tecla fija del panel"), effective});
            continue;
        }
        auto* edit = new QKeySequenceEdit(effective, table);
        edit->setMaximumSequenceLength(1);
        const int row = table->rowCount();
        table->insertRow(row);
        table->setItem(row, 0, new QTableWidgetItem(*label));
        table->setItem(row, 1, new QTableWidgetItem(binding.sequence.toString(QKeySequence::NativeText)));
        table->setCellWidget(row, 2, edit);
        m_rows.append({*label, binding.sequence, edit});
    }
    table->resizeColumnToContents(1);

    auto* note = new QLabel(tr("Haz clic en la columna «Atajo» y pulsa la combinación nueva; Supr o Retroceso la quitan. "
                               "Los textos de los menús siguen mostrando el atajo original."),
                            this);
    note->setWordWrap(true);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    auto* restore = buttons->addButton(tr("Restaurar originales"), QDialogButtonBox::ResetRole);
    buttons->addButton(HelpDialog::addHelpButton(this, QStringLiteral("shortcuts")), QDialogButtonBox::HelpRole);
    connect(restore, &QPushButton::clicked, this, [this]() {
        for (const Row& row : m_rows)
            row.edit->setKeySequence(row.original);
    });
    connect(buttons, &QDialogButtonBox::accepted, this, [this]() {
        const QString problem = findConflict();
        if (!problem.isEmpty()) {
            QMessageBox::warning(this, windowTitle(), problem);
            return;
        }
        accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(note);
    layout->addWidget(table, 1);
    layout->addWidget(buttons);
}

input::KeyRemap ShortcutsDialog::remaps() const {
    input::KeyRemap out;
    for (const Row& row : m_rows) {
        const QKeySequence now = row.edit->keySequence();
        if (now != row.original)
            out.insert(portable(row.original), portable(now));
    }
    return out;
}

QString ShortcutsDialog::findConflict() const {
    QHash<QString, QStringList> users; // key -> who uses it
    for (const Row& row : m_rows) {
        const QKeySequence now = row.edit->keySequence();
        if (now.isEmpty())
            continue;
        if (isBareTypingKey(now))
            return tr("«%1»: una tecla suelta (letra, número o signo) chocaría con la escritura rápida de nombres. Usa Ctrl, Alt o Mayús con ella.")
                .arg(now.toString(QKeySequence::NativeText));
        users[portable(now)].append(row.label);
    }
    for (const auto& fixed : m_fixed) {
        if (!fixed.second.isEmpty())
            users[portable(fixed.second)].append(fixed.first);
    }
    for (auto it = users.cbegin(); it != users.cend(); ++it) {
        if (it.value().size() > 1)
            return tr("El atajo %1 está asignado a más de un comando: %2.")
                .arg(QKeySequence(it.key(), QKeySequence::PortableText).toString(QKeySequence::NativeText),
                     it.value().join(QStringLiteral(", ")));
    }
    return {};
}

} // namespace rc::ui
