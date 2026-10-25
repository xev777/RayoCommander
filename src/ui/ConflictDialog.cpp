// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/ConflictDialog.h"

#include <QDialogButtonBox>
#include <QHeaderView>
#include <QLabel>
#include <QLocale>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include <cstdlib>

namespace rc::ui {

using operations::Conflict;
using operations::OverwritePolicy;

namespace {

QString describe(qint64 size, const QDateTime& modified) {
    return QStringLiteral("%1  —  %2").arg(QLocale().formattedDataSize(size),
                                            modified.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")));
}

QString difference(const Conflict& c) {
    const qint64 delta = c.destModified.secsTo(c.sourceModified); // >0: incoming is newer
    if (c.sourceSize == c.destSize && std::abs(delta) <= 2)
        return QObject::tr("Idénticos (mismo tamaño y fecha)");
    QString text;
    if (delta > 2)
        text = QObject::tr("El nuevo es más reciente");
    else if (delta < -2)
        text = QObject::tr("El existente es más reciente");
    else
        text = QObject::tr("Misma fecha");
    if (c.sourceSize != c.destSize)
        text += c.sourceSize > c.destSize ? QObject::tr(", el nuevo es más grande") : QObject::tr(", el nuevo es más pequeño");
    return text;
}

} // namespace

ConflictDialog::ConflictDialog(const QVector<Conflict>& conflicts, bool truncated, bool isMove, QWidget* parent)
    : QDialog(parent) {
    setWindowTitle(tr("Ya existe"));
    resize(900, 460);

    auto* header = new QLabel(
        (conflicts.size() == 1 ? tr("Ya existe 1 archivo en el destino.")
                               : tr("Ya existen %1 archivos en el destino.").arg(conflicts.size()))
        + (truncated ? tr(" (lista recortada)") : QString())
        + QLatin1Char('\n')
        + (isMove ? tr("Al mover, el origen se elimina solo de los archivos que se copien; los omitidos se quedan donde están.")
                  : tr("Elige qué hacer; se aplica a todos los conflictos de esta operación.")));
    header->setWordWrap(true);

    auto* table = new QTableWidget(conflicts.size(), 4, this);
    table->setHorizontalHeaderLabels({ tr("Archivo"), tr("Nuevo (origen)"), tr("Existente (destino)"), tr("Diferencia") });
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->verticalHeader()->setVisible(false);
    table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    for (int row = 0; row < conflicts.size(); ++row) {
        const Conflict& c = conflicts.at(row);
        table->setItem(row, 0, new QTableWidgetItem(c.name));
        table->item(row, 0)->setToolTip(tr("Origen: %1\nDestino: %2").arg(c.sourcePath, c.destPath));
        table->setItem(row, 1, new QTableWidgetItem(describe(c.sourceSize, c.sourceModified)));
        table->setItem(row, 2, new QTableWidgetItem(describe(c.destSize, c.destModified)));
        table->setItem(row, 3, new QTableWidgetItem(difference(c)));
    }

    auto* buttons = new QDialogButtonBox(this);
    QPushButton* keepBoth = nullptr;
    const auto addChoice = [&](const QString& label, OverwritePolicy policy, const QString& tip) {
        auto* b = buttons->addButton(label, QDialogButtonBox::AcceptRole);
        if (policy == OverwritePolicy::Rename)
            keepBoth = b;
        b->setToolTip(tip);
        connect(b, &QPushButton::clicked, this, [this, policy]() {
            m_policy = policy;
            accept();
        });
    };
    addChoice(tr("Sobrescribir todos"), OverwritePolicy::Overwrite, tr("Reemplaza los archivos existentes."));
    addChoice(tr("Solo si es más nuevo"), OverwritePolicy::OverwriteIfNewer,
              tr("Reemplaza únicamente cuando el nuevo es más reciente; omite el resto."));
    addChoice(tr("Mantener ambos"), OverwritePolicy::Rename, tr("Copia el nuevo con otro nombre: \"nombre (2).ext\"."));
    addChoice(tr("Omitir todos"), OverwritePolicy::Skip, tr("No toca los existentes; con Mover, el origen se queda."));
    buttons->addButton(QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    // Enter/Space must never trigger something destructive by accident: the table doesn't take
    // focus, and the preselected choice is "Mantener ambos" (nothing is lost either way).
    table->setFocusPolicy(Qt::NoFocus);
    keepBoth->setDefault(true);
    keepBoth->setFocus();

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(header);
    layout->addWidget(table, 1);
    layout->addWidget(buttons);
}

} // namespace rc::ui
