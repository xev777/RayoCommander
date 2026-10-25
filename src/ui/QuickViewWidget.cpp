// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/QuickViewWidget.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QLabel>
#include <QLocale>
#include <QPlainTextEdit>

namespace rc::ui {

namespace {
constexpr qint64 kMaxPreviewBytes = 64 * 1024;
constexpr qint64 kMaxImageBytes = 64LL * 1024 * 1024; // don't decode multi-hundred-MB images on every cursor move
}

QuickViewWidget::QuickViewWidget(QWidget* parent) : QStackedWidget(parent) {
    m_text = new QPlainTextEdit(this);
    m_text->setReadOnly(true);
    m_text->setLineWrapMode(QPlainTextEdit::NoWrap);
    m_image = new QLabel(this);
    m_image->setAlignment(Qt::AlignCenter);
    addWidget(m_text);
    addWidget(m_image);
}

void QuickViewWidget::showMessage(const QString& text) {
    m_text->setPlainText(text);
    setCurrentWidget(m_text);
}

void QuickViewWidget::showPath(const QString& path) {
    m_lastPath = path;
    const QFileInfo info(path);
    if (path.isEmpty() || !info.exists()) {
        showMessage(QString());
        return;
    }
    if (info.isDir()) {
        const auto entries = QDir(path).entryList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::System | QDir::Hidden);
        showMessage(tr("Carpeta: %1\n%2 elementos").arg(info.fileName()).arg(entries.size()));
        return;
    }

    const QString summary = tr("%1\n%2 — modificado %3\n\n")
                                .arg(info.fileName(), QLocale().formattedDataSize(info.size()),
                                     info.lastModified().toString(QStringLiteral("yyyy-MM-dd HH:mm")));

    if (info.size() <= kMaxImageBytes) {
        QImageReader reader(path);
        reader.setAutoTransform(true);
        if (reader.canRead()) {
            const QImage image = reader.read();
            if (!image.isNull()) {
                m_image->setPixmap(QPixmap::fromImage(image).scaled(size() - QSize(8, 8), Qt::KeepAspectRatio,
                                                                      Qt::SmoothTransformation));
                setCurrentWidget(m_image);
                return;
            }
        }
    }

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        showMessage(summary + tr("(no se puede leer)"));
        return;
    }
    const QByteArray head = file.read(kMaxPreviewBytes);
    if (head.contains('\0')) { // NUL byte: treat as binary, don't dump garbage into the widget
        showMessage(summary + tr("(archivo binario)"));
        return;
    }
    showMessage(summary + QString::fromUtf8(head) + (file.atEnd() ? QString() : tr("\n\n[…vista truncada a 64 KB]")));
}

} // namespace rc::ui
