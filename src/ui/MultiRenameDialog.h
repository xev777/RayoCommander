// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "filesystem/AudioTags.h"

#include <QDialog>
#include <QHash>
#include <QPair>
#include <QRegularExpression>
#include <QSet>
#include <QStringList>
#include <QVector>

class QCheckBox;
class QComboBox;
class QLineEdit;
class QListWidget;
class QSpinBox;
class QTimer;

namespace rc::ui {

/// Ctrl+M: batch-rename the marked files in the active panel. Find/replace plus
/// optional sequential numbering, with a live old-name -> new-name preview before
/// anything actually renames.
class MultiRenameDialog : public QDialog {
    Q_OBJECT
public:
    MultiRenameDialog(QString directory, QStringList fileNames, QWidget* parent = nullptr);

    /// (old absolute path, new absolute path) for every rename that actually succeeded --
    /// valid after the dialog closes accepted, lets the caller build a Ctrl+Z undo entry.
    const QVector<QPair<QString, QString>>& renamedPairs() const { return m_renamedPairs; }

private:
    void updatePreview();
    QString buildNewName(const QString& originalName, int index) const;
    /// True when the tag template is in use and this file has no tag for a token it needs.
    bool lacksTags(const QString& fileName) const;
    const filesystem::AudioTags& tagsOf(const QString& fileName) const;
    void performRename();

    QString m_directory;
    QStringList m_fileNames;

    QLineEdit* m_findEdit;
    QLineEdit* m_replaceEdit;
    QLineEdit* m_templateEdit;
    mutable QHash<QString, filesystem::AudioTags> m_tagCache;
    mutable QHash<QString, QString> m_dateCache;  // file name -> modification date text (one stat per file)
    mutable QRegularExpression m_regex;           // compiled once per pattern, not once per file
    mutable QString m_regexSource;
    QSet<QString> m_existingNames;                // lower-case names already in the folder
    QSet<QString> m_selectedNames;                // lower-case names being renamed
    QTimer* m_previewTimer = nullptr;             // debounce: the preview is rebuilt once typing pauses
    QCheckBox* m_regexCheck;
    QCheckBox* m_tidyCheck;
    QCheckBox* m_accentsCheck;
    QComboBox* m_caseCombo;
    QComboBox* m_dateCombo;
    QCheckBox* m_numberCheck;
    QSpinBox* m_startNumberSpin;
    QSpinBox* m_digitsSpin;
    QListWidget* m_preview;

    QVector<QPair<QString, QString>> m_renamedPairs;
};

} // namespace rc::ui
