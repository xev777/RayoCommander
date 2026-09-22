// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QPlainTextEdit>

namespace rc::ui {

/// A QPlainTextEdit with a line-number gutter and a highlighted current line -- the
/// standard Qt "Code Editor" pattern (a side QWidget that repaints itself off the
/// editor's blockCountChanged/updateRequest/cursorPositionChanged signals). Kept
/// separate from EditorDialog so the gutter/highlighting logic is reusable and doesn't
/// clutter the dialog's own find/replace/status-bar wiring.
class LineNumberArea;

class CodeEditor : public QPlainTextEdit {
    Q_OBJECT
public:
    explicit CodeEditor(QWidget* parent = nullptr);

    void lineNumberAreaPaintEvent(class QPaintEvent* event);
    int lineNumberAreaWidth() const;

protected:
    void resizeEvent(QResizeEvent* event) override;

private slots:
    void updateLineNumberAreaWidth(int newBlockCount);
    void highlightCurrentLine();
    void updateLineNumberArea(const QRect& rect, int dy);

private:
    LineNumberArea* m_lineNumberArea;
};

} // namespace rc::ui
