// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/ViewerDialog.h"

#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QImageReader>
#include <QLabel>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

namespace rc::ui {

namespace {
// The *rendered* window, not the mapped one: converting bytes to a QString (text mode)
// or a hex dump is what actually costs memory/time, so that stays capped and growable via
// "Cargar más" even though the underlying mmap already covers the whole file cheaply.
constexpr qint64 kWindowBytes = 5 * 1024 * 1024;

bool looksLikeImage(const QString& path) {
    const QByteArray suffix = QFileInfo(path).suffix().toLower().toLatin1();
    // Asking the actually-loaded QImageReader plugins (not a hardcoded list) means this
    // stays accurate to whatever formats this particular build/platform can really
    // decode -- e.g. SVG only counts if the svg imageformat plugin is present.
    for (const QByteArray& format : QImageReader::supportedImageFormats()) {
        if (format.toLower() == suffix)
            return true;
    }
    return false;
}
} // namespace

ViewerDialog::ViewerDialog(QString path, QWidget* parent) : QDialog(parent), m_path(std::move(path)), m_file(m_path) {
    setWindowTitle(tr("Ver: %1").arg(QFileInfo(m_path).fileName()));
    resize(720, 560);

    m_isImage = looksLikeImage(m_path);

    m_textEdit = new QPlainTextEdit(this);
    m_textEdit->setReadOnly(true);
    m_textEdit->setLineWrapMode(QPlainTextEdit::NoWrap);
    QFont mono(QStringLiteral("Consolas"));
    mono.setStyleHint(QFont::Monospace);
    m_textEdit->setFont(mono);

    m_imageLabel = new QLabel;
    m_imageLabel->setAlignment(Qt::AlignCenter);
    m_imageScrollArea = new QScrollArea(this);
    m_imageScrollArea->setWidget(m_imageLabel);
    m_imageScrollArea->setWidgetResizable(true);
    m_imageScrollArea->setVisible(false);

    m_modeButton = new QPushButton(tr("Ver en hexadecimal"), this);
    connect(m_modeButton, &QPushButton::clicked, this, &ViewerDialog::toggleMode);

    m_loadMoreButton = new QPushButton(tr("Cargar más"), this);
    m_loadMoreButton->setVisible(false);
    connect(m_loadMoreButton, &QPushButton::clicked, this, &ViewerDialog::loadMore);

    auto* buttonRow = new QHBoxLayout;
    buttonRow->addWidget(m_modeButton);
    buttonRow->addWidget(m_loadMoreButton);
    buttonRow->addStretch(1);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(m_textEdit, 1);
    layout->addWidget(m_imageScrollArea, 1);
    layout->addLayout(buttonRow);

    if (m_isImage)
        loadImage();
    else
        loadText();
}

ViewerDialog::~ViewerDialog() {
    if (m_mapped)
        m_file.unmap(m_mapped);
}

bool ViewerDialog::ensureMapped() {
    if (m_mapped)
        return true;
    if (!m_file.isOpen() && !m_file.open(QIODevice::ReadOnly))
        return false;

    m_mappedSize = m_file.size();
    if (m_mappedSize == 0)
        return false; // QFile::map() requires size > 0; an empty file has nothing to map

    m_mapped = m_file.map(0, m_mappedSize);
    return m_mapped != nullptr;
}

void ViewerDialog::toggleMode() {
    m_hexMode = !m_hexMode;
    m_modeButton->setText(m_hexMode ? (m_isImage ? tr("Ver imagen") : tr("Ver como texto"))
                                     : tr("Ver en hexadecimal"));
    if (m_hexMode) {
        loadHex();
    } else if (m_isImage) {
        loadImage();
    } else {
        loadText();
    }
}

void ViewerDialog::loadImage() {
    m_imageScrollArea->setVisible(true);
    m_textEdit->setVisible(false);

    const QPixmap pixmap(m_path);
    if (pixmap.isNull()) {
        m_imageScrollArea->setVisible(false);
        m_textEdit->setVisible(true);
        m_textEdit->setPlainText(tr("No se pudo abrir la imagen."));
        return;
    }
    m_imageLabel->setPixmap(pixmap.scaled(QSize(1600, 1600), Qt::KeepAspectRatio, Qt::SmoothTransformation));
}

void ViewerDialog::loadText() {
    m_imageScrollArea->setVisible(false);
    m_textEdit->setVisible(true);

    if (!ensureMapped()) {
        m_textEdit->setPlainText(m_mappedSize == 0 ? tr("(archivo vacío)") : tr("No se pudo abrir el archivo."));
        m_loadMoreButton->setVisible(false);
        return;
    }
    if (m_windowBytes == 0)
        m_windowBytes = qMin(kWindowBytes, m_mappedSize);

    const QByteArray data = QByteArray::fromRawData(reinterpret_cast<const char*>(m_mapped), m_windowBytes);
    QString text = QString::fromUtf8(data);
    if (m_windowBytes < m_mappedSize)
        text += tr("\n\n[... mostrando los primeros %1 MB de %2 MB -- \"Cargar más\" para ver más ...]")
                    .arg(m_windowBytes / (1024 * 1024))
                    .arg(m_mappedSize / (1024 * 1024));
    m_textEdit->setPlainText(text);
    m_loadMoreButton->setVisible(m_windowBytes < m_mappedSize);
}

void ViewerDialog::loadHex() {
    m_imageScrollArea->setVisible(false);
    m_textEdit->setVisible(true);

    if (!ensureMapped()) {
        m_textEdit->setPlainText(m_mappedSize == 0 ? tr("(archivo vacío)") : tr("No se pudo abrir el archivo."));
        m_loadMoreButton->setVisible(false);
        return;
    }
    if (m_windowBytes == 0)
        m_windowBytes = qMin(kWindowBytes, m_mappedSize);

    const QByteArray data = QByteArray::fromRawData(reinterpret_cast<const char*>(m_mapped), m_windowBytes);
    QString out;
    out.reserve(data.size() * 4);

    for (qint64 offset = 0; offset < data.size(); offset += 16) {
        const QByteArray line = data.mid(offset, 16);
        out += QStringLiteral("%1  ").arg(offset, 8, 16, QLatin1Char('0'));

        for (int i = 0; i < 16; ++i) {
            if (i < line.size())
                out += QStringLiteral("%1 ").arg(static_cast<quint8>(line[i]), 2, 16, QLatin1Char('0'));
            else
                out += QStringLiteral("   ");
            if (i == 7)
                out += QLatin1Char(' ');
        }

        out += QStringLiteral(" ");
        for (const char c : line)
            out += (c >= 0x20 && c < 0x7f) ? QLatin1Char(c) : QLatin1Char('.');
        out += QLatin1Char('\n');
    }
    if (m_windowBytes < m_mappedSize)
        out += tr("\n[... mostrando los primeros %1 MB de %2 MB -- \"Cargar más\" para ver más ...]")
                   .arg(m_windowBytes / (1024 * 1024))
                   .arg(m_mappedSize / (1024 * 1024));

    m_textEdit->setPlainText(out);
    m_loadMoreButton->setVisible(m_windowBytes < m_mappedSize);
}

void ViewerDialog::loadMore() {
    m_windowBytes = qMin(m_windowBytes + kWindowBytes, m_mappedSize);
    if (m_hexMode)
        loadHex();
    else
        loadText();
}

} // namespace rc::ui
