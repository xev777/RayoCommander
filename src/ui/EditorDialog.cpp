// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/EditorDialog.h"

#include <QCloseEvent>
#include <QDialogButtonBox>
#include <QFile>
#include <QFileInfo>
#include <QLabel>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>

namespace rc::ui {

EditorDialog::EditorDialog(QString path, QWidget* parent) : QDialog(parent), m_path(std::move(path)) {
    setWindowTitle(tr("Editar: %1").arg(QFileInfo(m_path).fileName()));
    resize(720, 560);

    m_editor = new QPlainTextEdit(this);
    QFont mono(QStringLiteral("Consolas"));
    mono.setStyleHint(QFont::Monospace);
    m_editor->setFont(mono);

    QFile file(m_path);
    if (file.open(QIODevice::ReadOnly))
        m_editor->setPlainText(QString::fromUtf8(file.readAll()));
    m_editor->document()->setModified(false);

    m_statusLabel = new QLabel(this);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Close, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &EditorDialog::save);
    connect(buttons, &QDialogButtonBox::rejected, this, &EditorDialog::close);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(m_editor, 1);
    layout->addWidget(m_statusLabel);
    layout->addWidget(buttons);
}

void EditorDialog::save() {
    QFile file(m_path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        QMessageBox::warning(this, tr("Editar"), tr("No se pudo guardar el archivo."));
        return;
    }
    file.write(m_editor->toPlainText().toUtf8());
    m_editor->document()->setModified(false);
    m_statusLabel->setText(tr("Guardado."));
}

bool EditorDialog::confirmDiscardIfDirty() {
    if (!m_editor->document()->isModified())
        return true;
    const auto answer = QMessageBox::question(this, tr("Editar"), tr("Hay cambios sin guardar. ¿Descartarlos?"),
                                                QMessageBox::Discard | QMessageBox::Cancel);
    return answer == QMessageBox::Discard;
}

void EditorDialog::closeEvent(QCloseEvent* event) {
    if (confirmDiscardIfDirty())
        event->accept();
    else
        event->ignore();
}

} // namespace rc::ui
