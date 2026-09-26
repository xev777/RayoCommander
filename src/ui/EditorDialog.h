// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDialog>

class QLabel;
class QLineEdit;
class QCheckBox;
class QWidget;

namespace rc::ui {

class CodeEditor;
class SyntaxHighlighter;

/// F4: a Notepad++-lite built-in editor -- line numbers, basic syntax highlighting for
/// a handful of common languages (by extension), find/replace, go-to-line, word-wrap
/// toggle, and a status bar. Deliberately not a full IDE: no project view, no
/// auto-complete, no plugins -- just enough to comfortably edit a config file or a
/// short script without leaving the file manager.
class EditorDialog : public QDialog {
    Q_OBJECT
public:
    EditorDialog(QString path, QWidget* parent = nullptr);

private:
    void save();
    void closeEvent(QCloseEvent* event) override;
    /// True if it's OK to proceed with closing: either there was nothing unsaved, the user
    /// chose "Guardar" (and it actually succeeded), or they chose "No guardar". False only
    /// for "Cancelar", or a failed save the user didn't dismiss as "close anyway".
    bool confirmCloseWithUnsavedChanges();
    void updateStatusBar();

    void showFindBar(bool withReplace);
    void hideFindBar();
    void findNext(bool backward = false);
    void replaceOne();
    void replaceAll();
    void goToLine();

    QString m_path;
    CodeEditor* m_editor;
    SyntaxHighlighter* m_highlighter = nullptr;
    QLabel* m_statusLabel;

    QWidget* m_findBar;
    QLineEdit* m_findEdit;
    QLineEdit* m_replaceEdit;
    QCheckBox* m_caseSensitiveCheck;
    bool m_replaceMode = false;
};

} // namespace rc::ui
