// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/EditorDialog.h"
#include "ui/CodeEditor.h"
#include "ui/SyntaxHighlighter.h"

#include <QCheckBox>
#include <QCloseEvent>
#include <QDialogButtonBox>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QShortcut>
#include <QTextBlock>
#include <QTextDocument>
#include <QVBoxLayout>

namespace rc::ui {

EditorDialog::EditorDialog(QString path, QWidget* parent) : QDialog(parent), m_path(std::move(path)) {
    setWindowTitle(tr("Editar: %1").arg(QFileInfo(m_path).fileName()));
    resize(820, 620);

    m_editor = new CodeEditor(this);
    QFont mono(QStringLiteral("Consolas"));
    mono.setStyleHint(QFont::Monospace);
    m_editor->setFont(mono);
    m_editor->setLineWrapMode(QPlainTextEdit::NoWrap);

    const EditorLanguage language = detectLanguage(m_path);
    if (language != EditorLanguage::PlainText)
        m_highlighter = new SyntaxHighlighter(language, m_editor->document());

    QFile file(m_path);
    if (file.open(QIODevice::ReadOnly))
        m_editor->setPlainText(QString::fromUtf8(file.readAll()));
    m_editor->document()->setModified(false);

    connect(m_editor, &QPlainTextEdit::cursorPositionChanged, this, &EditorDialog::updateStatusBar);
    connect(m_editor, &QPlainTextEdit::modificationChanged, this, [this](bool) { updateStatusBar(); });

    // --- Find/replace bar (hidden until Ctrl+F / Ctrl+H) ---
    m_findBar = new QWidget(this);
    m_findEdit = new QLineEdit(m_findBar);
    m_findEdit->setPlaceholderText(tr("Buscar..."));
    m_replaceEdit = new QLineEdit(m_findBar);
    m_replaceEdit->setPlaceholderText(tr("Reemplazar por..."));
    m_caseSensitiveCheck = new QCheckBox(tr("Mayús/minús"), m_findBar);
    auto* findNextButton = new QPushButton(tr("Siguiente"), m_findBar);
    auto* findPrevButton = new QPushButton(tr("Anterior"), m_findBar);
    auto* replaceButton = new QPushButton(tr("Reemplazar"), m_findBar);
    auto* replaceAllButton = new QPushButton(tr("Reemplazar todo"), m_findBar);
    auto* closeFindButton = new QPushButton(tr("✕"), m_findBar);
    closeFindButton->setFixedWidth(28);

    auto* findLayout = new QHBoxLayout(m_findBar);
    findLayout->setContentsMargins(2, 2, 2, 2);
    findLayout->addWidget(m_findEdit, 1);
    findLayout->addWidget(findPrevButton);
    findLayout->addWidget(findNextButton);
    findLayout->addWidget(m_replaceEdit, 1);
    findLayout->addWidget(replaceButton);
    findLayout->addWidget(replaceAllButton);
    findLayout->addWidget(m_caseSensitiveCheck);
    findLayout->addWidget(closeFindButton);
    m_findBar->hide();

    connect(m_findEdit, &QLineEdit::returnPressed, this, [this]() { findNext(); });
    connect(findNextButton, &QPushButton::clicked, this, [this]() { findNext(); });
    connect(findPrevButton, &QPushButton::clicked, this, [this]() { findNext(true); });
    connect(replaceButton, &QPushButton::clicked, this, &EditorDialog::replaceOne);
    connect(replaceAllButton, &QPushButton::clicked, this, &EditorDialog::replaceAll);
    connect(closeFindButton, &QPushButton::clicked, this, &EditorDialog::hideFindBar);

    // --- Status bar ---
    m_statusLabel = new QLabel(this);
    auto* wordWrapCheck = new QCheckBox(tr("Ajuste de línea"), this);
    connect(wordWrapCheck, &QCheckBox::toggled, this, [this](bool checked) {
        m_editor->setLineWrapMode(checked ? QPlainTextEdit::WidgetWidth : QPlainTextEdit::NoWrap);
    });
    auto* statusLayout = new QHBoxLayout;
    statusLayout->addWidget(m_statusLabel, 1);
    statusLayout->addWidget(wordWrapCheck);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Close, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &EditorDialog::save);
    connect(buttons, &QDialogButtonBox::rejected, this, &EditorDialog::close);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(m_editor, 1);
    layout->addWidget(m_findBar);
    layout->addLayout(statusLayout);
    layout->addWidget(buttons);

    auto* saveShortcut = new QShortcut(QKeySequence::Save, this);
    connect(saveShortcut, &QShortcut::activated, this, &EditorDialog::save);
    auto* findShortcut = new QShortcut(QKeySequence::Find, this);
    connect(findShortcut, &QShortcut::activated, this, [this]() { showFindBar(false); });
    auto* replaceShortcut = new QShortcut(QKeySequence::Replace, this);
    connect(replaceShortcut, &QShortcut::activated, this, [this]() { showFindBar(true); });
    auto* goToLineShortcut = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_G), this);
    connect(goToLineShortcut, &QShortcut::activated, this, &EditorDialog::goToLine);
    auto* findNextShortcut = new QShortcut(QKeySequence::FindNext, this);
    connect(findNextShortcut, &QShortcut::activated, this, [this]() { findNext(); });
    auto* closeFindShortcut = new QShortcut(QKeySequence(Qt::Key_Escape), m_findBar);
    closeFindShortcut->setContext(Qt::WidgetWithChildrenShortcut);
    connect(closeFindShortcut, &QShortcut::activated, this, &EditorDialog::hideFindBar);

    updateStatusBar();
}

void EditorDialog::save() {
    QFile file(m_path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        QMessageBox::warning(this, tr("Editar"), tr("No se pudo guardar el archivo."));
        return;
    }
    file.write(m_editor->toPlainText().toUtf8());
    m_editor->document()->setModified(false);
    updateStatusBar();
}

bool EditorDialog::confirmCloseWithUnsavedChanges() {
    if (!m_editor->document()->isModified())
        return true;
    // Three-way like every real editor (Notepad, VS Code, Word) offers on close with
    // unsaved changes -- "Descartar cambios" (as it was before) only gives a way to throw
    // work away or cancel, with no direct "save and close" path.
    const auto answer =
        QMessageBox::question(this, tr("Editar"), tr("Hay cambios sin guardar en \"%1\". ¿Guardarlos?")
                                                        .arg(QFileInfo(m_path).fileName()),
                               QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
    if (answer == QMessageBox::Cancel)
        return false;
    if (answer == QMessageBox::Save)
        save();
    // If Save just failed (save() already warned about that), isModified() is still true --
    // don't silently close over a save that didn't actually happen.
    return !m_editor->document()->isModified();
}

void EditorDialog::closeEvent(QCloseEvent* event) {
    if (confirmCloseWithUnsavedChanges())
        event->accept();
    else
        event->ignore();
}

void EditorDialog::updateStatusBar() {
    const QTextCursor cursor = m_editor->textCursor();
    const int line = cursor.blockNumber() + 1;
    const int column = cursor.positionInBlock() + 1;
    const int totalLines = m_editor->document()->blockCount();
    m_statusLabel->setText(tr("Línea %1, Columna %2 de %3 líneas — UTF-8%4")
                                .arg(line)
                                .arg(column)
                                .arg(totalLines)
                                .arg(m_editor->document()->isModified() ? tr(" — modificado") : QString()));
}

void EditorDialog::showFindBar(bool withReplace) {
    m_replaceMode = withReplace;
    m_replaceEdit->setVisible(withReplace);
    m_findBar->show();
    m_findEdit->setFocus();
    m_findEdit->selectAll();
}

void EditorDialog::hideFindBar() {
    m_findBar->hide();
    m_editor->setFocus();
}

void EditorDialog::findNext(bool backward) {
    const QString needle = m_findEdit->text();
    if (needle.isEmpty())
        return;

    QTextDocument::FindFlags flags;
    if (backward)
        flags |= QTextDocument::FindBackward;
    if (m_caseSensitiveCheck->isChecked())
        flags |= QTextDocument::FindCaseSensitively;

    if (m_editor->find(needle, flags))
        return;

    // Wrap around: retry once from the start (or end, for backward) of the document.
    QTextCursor cursor = m_editor->textCursor();
    cursor.movePosition(backward ? QTextCursor::End : QTextCursor::Start);
    m_editor->setTextCursor(cursor);
    if (!m_editor->find(needle, flags))
        QMessageBox::information(this, tr("Buscar"), tr("No se encontró \"%1\".").arg(needle));
}

void EditorDialog::replaceOne() {
    QTextCursor cursor = m_editor->textCursor();
    const Qt::CaseSensitivity cs = m_caseSensitiveCheck->isChecked() ? Qt::CaseSensitive : Qt::CaseInsensitive;
    if (cursor.hasSelection() && cursor.selectedText().compare(m_findEdit->text(), cs) == 0)
        cursor.insertText(m_replaceEdit->text());
    findNext();
}

void EditorDialog::replaceAll() {
    const QString needle = m_findEdit->text();
    if (needle.isEmpty())
        return;

    QTextDocument::FindFlags flags;
    if (m_caseSensitiveCheck->isChecked())
        flags |= QTextDocument::FindCaseSensitively;

    QTextCursor cursor = m_editor->textCursor();
    cursor.movePosition(QTextCursor::Start);
    m_editor->setTextCursor(cursor);

    int count = 0;
    while (m_editor->find(needle, flags)) {
        m_editor->textCursor().insertText(m_replaceEdit->text());
        ++count;
    }
    QMessageBox::information(this, tr("Reemplazar todo"), tr("%1 reemplazo(s) realizados.").arg(count));
}

void EditorDialog::goToLine() {
    bool ok = false;
    const int totalLines = m_editor->document()->blockCount();
    const int line = QInputDialog::getInt(this, tr("Ir a la línea"), tr("Línea (1-%1):").arg(totalLines),
                                           m_editor->textCursor().blockNumber() + 1, 1, totalLines, 1, &ok);
    if (!ok)
        return;

    const QTextBlock block = m_editor->document()->findBlockByNumber(line - 1);
    QTextCursor cursor(block);
    m_editor->setTextCursor(cursor);
    m_editor->centerCursor();
}

} // namespace rc::ui
