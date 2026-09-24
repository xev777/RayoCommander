// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/CommandId.h"

#include <QDialog>
#include <QVector>

class QLineEdit;
class QListWidget;

namespace rc::ui {

/// Ctrl+Shift+P: "Proporciona un buscador rápido autocompletado para ejecutar cualquier
/// función interna mediante el teclado sin usar los menús superiores" -- one label per
/// invokable command, filtered live as the user types, Enter runs the highlighted one.
struct CommandPaletteEntry {
    core::CommandId command;
    QString label;        // e.g. "Copiar"
    QString shortcutHint; // e.g. "F5" -- empty if the command has no key binding
};

class CommandPaletteDialog : public QDialog {
    Q_OBJECT
public:
    explicit CommandPaletteDialog(QVector<CommandPaletteEntry> entries, QWidget* parent = nullptr);

    /// Only meaningful when exec() returned QDialog::Accepted.
    core::CommandId chosenCommand() const { return m_chosenCommand; }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void updateFilter(const QString& text);
    void acceptCurrent();

    QVector<CommandPaletteEntry> m_entries;
    QLineEdit* m_searchEdit;
    QListWidget* m_list;
    core::CommandId m_chosenCommand = core::CommandId::Cancel;
};

} // namespace rc::ui
