// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QStackedWidget>

class QLabel;
class QPlainTextEdit;

namespace rc::ui {

/// Total-Commander-style "Quick View" (Ctrl+Q): a read-only preview of whatever the
/// active panel's cursor is on -- image, text (first 64 KB), or a short summary for
/// folders/binary files. Never loads more than a bounded amount of data, so it's safe to
/// leave open while arrowing through huge files.
class QuickViewWidget : public QStackedWidget {
    Q_OBJECT
public:
    explicit QuickViewWidget(QWidget* parent = nullptr);

    void showPath(const QString& path);

private:
    void showMessage(const QString& text);

    QLabel* m_image;
    QPlainTextEdit* m_text;
    QString m_lastPath;
    QSize m_lastSize;
};

} // namespace rc::ui
