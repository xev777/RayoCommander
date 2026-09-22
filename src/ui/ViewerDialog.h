// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDialog>

class QPlainTextEdit;
class QPushButton;

namespace rc::ui {

/// F3: a read-only view of one file, text or hex. Never executes the file merely
/// because it was selected for viewing (security requirement from the spec) -- this
/// only ever reads bytes and displays them.
class ViewerDialog : public QDialog {
    Q_OBJECT
public:
    ViewerDialog(QString path, QWidget* parent = nullptr);

private:
    void loadText();
    void loadHex();
    void toggleMode();

    QString m_path;
    bool m_hexMode = false;
    QPlainTextEdit* m_textEdit;
    QPushButton* m_modeButton;
};

} // namespace rc::ui
