// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/ViewerDialog.h"

#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QLabel>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

namespace rc::ui {

namespace {
// Viewing is meant to be quick, not a general-purpose file browser for gigabyte files --
// cap how much we read so F3 on a huge file doesn't stall the UI or blow up memory.
constexpr qint64 kMaxBytesToLoad = 5 * 1024 * 1024;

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

ViewerDialog::ViewerDialog(QString path, QWidget* parent) : QDialog(parent), m_path(std::move(path)) {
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

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(m_textEdit, 1);
    layout->addWidget(m_imageScrollArea, 1);
    layout->addWidget(m_modeButton);

    if (m_isImage)
        loadImage();
    else
        loadText();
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

    QFile file(m_path);
    if (!file.open(QIODevice::ReadOnly)) {
        m_textEdit->setPlainText(tr("No se pudo abrir el archivo."));
        return;
    }

    const QByteArray data = file.read(kMaxBytesToLoad);
    QString text = QString::fromUtf8(data);
    if (file.bytesAvailable() > 0)
        text += tr("\n\n[... archivo truncado, mostrando los primeros %1 MB ...]").arg(kMaxBytesToLoad / (1024 * 1024));
    m_textEdit->setPlainText(text);
}

void ViewerDialog::loadHex() {
    m_imageScrollArea->setVisible(false);
    m_textEdit->setVisible(true);

    QFile file(m_path);
    if (!file.open(QIODevice::ReadOnly)) {
        m_textEdit->setPlainText(tr("No se pudo abrir el archivo."));
        return;
    }

    const QByteArray data = file.read(kMaxBytesToLoad);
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
    if (file.bytesAvailable() > 0)
        out += tr("\n[... archivo truncado, mostrando los primeros %1 MB ...]").arg(kMaxBytesToLoad / (1024 * 1024));

    m_textEdit->setPlainText(out);
}

} // namespace rc::ui
