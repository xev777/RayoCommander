// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDialog>

class QCheckBox;
class QLineEdit;

namespace rc::ui {

/// Alt+Enter: name, size/dates, and platform attributes for one file or directory --
/// read-only/hidden/system on Windows, owner/group/other rwx on Unix. Only one entry at
/// a time (matches Explorer/Total Commander's single-selection Properties dialog);
/// multi-selection attribute editing isn't part of this pass.
class PropertiesDialog : public QDialog {
    Q_OBJECT
public:
    PropertiesDialog(QString path, QWidget* parent = nullptr);

    /// Non-empty only if the "Nombre" field actually renamed the item -- lets the caller
    /// build a Ctrl+Z undo entry.
    QString renamedFrom() const { return m_renamedFrom; }
    QString renamedTo() const { return m_renamedTo; }

private:
    void save();

    QString m_path;
    QString m_renamedFrom;
    QString m_renamedTo;
    QLineEdit* m_nameEdit;

#ifdef Q_OS_WIN
    QCheckBox* m_readOnlyCheck;
    QCheckBox* m_hiddenCheck;
    QCheckBox* m_systemCheck;
#else
    QCheckBox* m_ownerRead;
    QCheckBox* m_ownerWrite;
    QCheckBox* m_ownerExec;
    QCheckBox* m_groupRead;
    QCheckBox* m_groupWrite;
    QCheckBox* m_groupExec;
    QCheckBox* m_otherRead;
    QCheckBox* m_otherWrite;
    QCheckBox* m_otherExec;
#endif
};

} // namespace rc::ui
