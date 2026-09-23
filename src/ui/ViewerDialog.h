// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDialog>

class QPlainTextEdit;
class QPushButton;
class QLabel;
class QScrollArea;

namespace rc::ui {

/// F3: a read-only view of one file -- text, hexadecimal, or (for a recognized image
/// extension) the image itself. Never executes the file merely because it was selected
/// for viewing (security requirement from the spec) -- this only ever reads bytes and
/// displays them.
class ViewerDialog : public QDialog {
    Q_OBJECT
public:
    ViewerDialog(QString path, QWidget* parent = nullptr);

private:
    void loadText();
    void loadHex();
    void loadImage();
    void toggleMode();

    QString m_path;
    bool m_isImage = false;
    bool m_hexMode = false;
    QPlainTextEdit* m_textEdit;
    QScrollArea* m_imageScrollArea;
    QLabel* m_imageLabel;
    QPushButton* m_modeButton;
};

} // namespace rc::ui
