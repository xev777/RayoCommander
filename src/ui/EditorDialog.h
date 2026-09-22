// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDialog>

class QPlainTextEdit;
class QLabel;

namespace rc::ui {

/// F4: a minimal built-in plain-text editor. Loads the file, lets it be edited, saves
/// back on demand or on close (with a discard-changes confirmation). No syntax
/// highlighting or configurable-external-editor support yet -- FR-010 only requires
/// "a configured editor or built-in editor when available", and this is the built-in one.
class EditorDialog : public QDialog {
    Q_OBJECT
public:
    EditorDialog(QString path, QWidget* parent = nullptr);

private:
    void save();
    void closeEvent(QCloseEvent* event) override;
    bool confirmDiscardIfDirty();

    QString m_path;
    QPlainTextEdit* m_editor;
    QLabel* m_statusLabel;
};

} // namespace rc::ui
