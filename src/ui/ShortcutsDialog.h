// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "input/KeymapTable.h"
#include "ui/CommandPaletteDialog.h"

#include <QDialog>
#include <QKeySequenceEdit>
#include <QVector>

class QTableWidget;

namespace rc::ui {

/// "Atajos de teclado": change the keys of the named commands (the ones in the command palette).
/// Navigation keys (arrows, Tab, Enter...) stay fixed, but they still count when checking for clashes.
class ShortcutsDialog : public QDialog {
    Q_OBJECT
public:
    ShortcutsDialog(const QVector<CommandPaletteEntry>& commands, const input::KeyRemap& current, QWidget* parent = nullptr);

    /// Only what differs from the defaults (default key -> new key, "" = unbound).
    input::KeyRemap remaps() const;

    /// Empty when the current choices are fine; otherwise a sentence saying what is wrong
    /// (a key shared by two commands, or a bare letter that would break type-ahead).
    QString findConflict() const;

private:
    struct Row {
        QString label;
        QKeySequence original;
        QKeySequenceEdit* edit;
    };
    QVector<Row> m_rows;
    QVector<QPair<QString, QKeySequence>> m_fixed; // label + effective key of bindings not listed above
};

} // namespace rc::ui
