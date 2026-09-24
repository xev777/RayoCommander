// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDialog>
#include <QFile>

class QPlainTextEdit;
class QPushButton;
class QLabel;
class QScrollArea;

namespace rc::ui {

/// F3: a read-only view of one file -- text, hexadecimal, or (for a recognized image
/// extension) the image itself. Never executes the file merely because it was selected
/// for viewing (security requirement from the spec) -- this only ever reads bytes and
/// displays them.
///
/// Text/hex modes are backed by a memory-mapped view of the file (QFile::map()) instead
/// of QFile::read(): opening a multi-gigabyte log or ISO maps near-instantly regardless
/// of size (the OS pages content in lazily, on actual access, rather than this dialog
/// reading it all upfront), and moving the visible window ("Cargar más") is just pointer
/// arithmetic into the mapping instead of another disk read from wherever the last one
/// left off.
class ViewerDialog : public QDialog {
    Q_OBJECT
public:
    ViewerDialog(QString path, QWidget* parent = nullptr);
    ~ViewerDialog() override;

private:
    bool ensureMapped();
    void loadText();
    void loadHex();
    void loadImage();
    void toggleMode();
    void loadMore();

    QString m_path;
    bool m_isImage = false;
    bool m_hexMode = false;
    QFile m_file;
    uchar* m_mapped = nullptr;
    qint64 m_mappedSize = 0;
    qint64 m_windowBytes = 0; // how much of m_mapped is currently rendered into m_textEdit
    QPlainTextEdit* m_textEdit;
    QScrollArea* m_imageScrollArea;
    QLabel* m_imageLabel;
    QPushButton* m_modeButton;
    QPushButton* m_loadMoreButton;
};

} // namespace rc::ui
