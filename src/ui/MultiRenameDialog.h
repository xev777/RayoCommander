// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDialog>
#include <QStringList>

class QCheckBox;
class QLineEdit;
class QListWidget;
class QSpinBox;

namespace rc::ui {

/// Ctrl+M: batch-rename the marked files in the active panel. Find/replace plus
/// optional sequential numbering, with a live old-name -> new-name preview before
/// anything actually renames.
class MultiRenameDialog : public QDialog {
    Q_OBJECT
public:
    MultiRenameDialog(QString directory, QStringList fileNames, QWidget* parent = nullptr);

private:
    void updatePreview();
    QString buildNewName(const QString& originalName, int index) const;
    void performRename();

    QString m_directory;
    QStringList m_fileNames;

    QLineEdit* m_findEdit;
    QLineEdit* m_replaceEdit;
    QCheckBox* m_numberCheck;
    QSpinBox* m_startNumberSpin;
    QSpinBox* m_digitsSpin;
    QListWidget* m_preview;
};

} // namespace rc::ui
