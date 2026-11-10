// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/ConflictDialog.h"
#include "ui/HelpDialog.h"

#include <QGridLayout>
#include <QFileIconProvider>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLocale>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include <QDir>

#include <algorithm>
#include <cstdlib>

namespace rc::ui {

using operations::Conflict;
using operations::OverwritePolicy;

namespace {

constexpr qint64 kSameTimeSecs = 2; // FAT's own timestamp granularity

QString humanDuration(qint64 secs) {
    secs = std::llabs(secs);
    const auto unit = [](qint64 n, const QString& one, const QString& many) {
        return QStringLiteral("%1 %2").arg(n).arg(n == 1 ? one : many);
    };
    if (secs < 60)
        return unit(secs, QObject::tr("segundo"), QObject::tr("segundos"));
    if (secs < 3600)
        return unit(secs / 60, QObject::tr("minuto"), QObject::tr("minutos"));
    if (secs < 86400)
        return unit(secs / 3600, QObject::tr("hora"), QObject::tr("horas"));
    if (secs < 86400 * 60)
        return unit(secs / 86400, QObject::tr("día"), QObject::tr("días"));
    return unit(secs / (86400 * 30), QObject::tr("mes"), QObject::tr("meses"));
}

enum class Relation { Identical, NewerIncoming, OlderIncoming, SameDateOtherSize };

Relation relationOf(const Conflict& c) {
    const qint64 delta = c.destModified.secsTo(c.sourceModified); // >0: incoming is newer
    if (std::llabs(delta) <= kSameTimeSecs)
        return c.sourceSize == c.destSize ? Relation::Identical : Relation::SameDateOtherSize;
    return delta > 0 ? Relation::NewerIncoming : Relation::OlderIncoming;
}

QString relationText(const Conflict& c) {
    const qint64 delta = c.destModified.secsTo(c.sourceModified);
    QString text;
    switch (relationOf(c)) {
    case Relation::Identical:
        return QObject::tr("Idénticos (mismo tamaño y fecha)");
    case Relation::NewerIncoming:
        text = QObject::tr("El nuevo es %1 más reciente").arg(humanDuration(delta));
        break;
    case Relation::OlderIncoming:
        text = QObject::tr("El nuevo es %1 más antiguo").arg(humanDuration(delta));
        break;
    case Relation::SameDateOtherSize:
        text = QObject::tr("Misma fecha");
        break;
    }
    if (c.sourceSize != c.destSize) {
        const qint64 diff = std::llabs(c.sourceSize - c.destSize);
        text += (c.sourceSize > c.destSize ? QObject::tr(", %1 más grande") : QObject::tr(", %1 más pequeño"))
                    .arg(QLocale().formattedDataSize(diff));
    }
    return text;
}

/// One side of the comparison, Windows-style: icon + name on top, then size and date, with
/// a small green "más reciente" tag on whichever side is newer.
QWidget* makeCard(const QString& title, const QString& path, qint64 size, const QDateTime& modified, bool newer,
                  QWidget* parent) {
    auto* frame = new QFrame(parent);
    frame->setFrameShape(QFrame::StyledPanel);
    auto* layout = new QHBoxLayout(frame);

    auto* icon = new QLabel(frame);
    icon->setPixmap(QFileIconProvider().icon(QFileInfo(path)).pixmap(32, 32));
    icon->setAlignment(Qt::AlignTop);
    layout->addWidget(icon);

    auto* text = new QLabel(frame);
    text->setTextFormat(Qt::RichText);
    text->setTextInteractionFlags(Qt::TextSelectableByMouse);
    text->setWordWrap(true);
    QString html = QStringLiteral("<b>%1</b><br>%2<br>%3<br>%4")
                       .arg(title.toHtmlEscaped(), QFileInfo(path).fileName().toHtmlEscaped(),
                            QLocale().formattedDataSize(size),
                            modified.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")));
    if (newer)
        html += QStringLiteral("<br><span style='color:#1a7f37;'><b>%1</b></span>").arg(QObject::tr("● más reciente"));
    text->setText(html);
    text->setToolTip(QDir::toNativeSeparators(path));
    layout->addWidget(text, 1);
    return frame;
}

} // namespace

ConflictDialog::ConflictDialog(const QVector<Conflict>& conflicts, bool truncated, bool isMove, QWidget* parent)
    : QDialog(parent) {
    setWindowTitle(isMove ? tr("Mover: el destino ya contiene archivos con el mismo nombre")
                          : tr("Copiar: el destino ya contiene archivos con el mismo nombre"));
    const Conflict& first = conflicts.first();
    const int total = conflicts.size();

    // Tallies for the summary line and for the "only if newer" button's count.
    int newer = 0, older = 0, identical = 0, other = 0;
    qint64 replacedBytes = 0;
    for (const Conflict& c : conflicts) {
        replacedBytes += c.destSize;
        switch (relationOf(c)) {
        case Relation::NewerIncoming:
            ++newer;
            break;
        case Relation::OlderIncoming:
            ++older;
            break;
        case Relation::Identical:
            ++identical;
            break;
        case Relation::SameDateOtherSize:
            ++other;
            break;
        }
    }

    auto* layout = new QVBoxLayout(this);

    auto* heading = new QLabel(this);
    heading->setWordWrap(true);
    heading->setText(
        (total == 1 ? tr("Ya existe un archivo con este nombre en la carpeta de destino.")
                    : tr("Ya existen <b>%1</b> archivos con el mismo nombre en la carpeta de destino%2.")
                          .arg(total)
                          .arg(truncated ? tr(" (o más)") : QString())));
    layout->addWidget(heading);

    auto* cards = new QHBoxLayout;
    const Relation rel = relationOf(first);
    cards->addWidget(makeCard(tr("Nuevo (origen)"), first.sourcePath, first.sourceSize, first.sourceModified,
                              rel == Relation::NewerIncoming, this));
    cards->addWidget(makeCard(tr("Existente (destino)"), first.destPath, first.destSize, first.destModified,
                              rel == Relation::OlderIncoming, this));
    layout->addLayout(cards);

    auto* difference = new QLabel(this);
    difference->setWordWrap(true);
    QString diffText = relationText(first);
    if (total > 1) {
        diffText += tr("   —   Resumen de los %1: %2 más nuevos, %3 más antiguos, %4 idénticos%5. "
                       "Se reemplazarían %6 en el destino.")
                        .arg(total)
                        .arg(newer)
                        .arg(older)
                        .arg(identical)
                        .arg(other > 0 ? tr(", %1 con otra diferencia").arg(other) : QString())
                        .arg(QLocale().formattedDataSize(replacedBytes));
    }
    difference->setText(diffText);
    layout->addWidget(difference);

    auto* choices = new QGridLayout;
    int choiceCount = 0;
    const auto addChoice = [&](const QString& title, const QString& description, OverwritePolicy policy,
                               bool preselect) {
        auto* b = new QPushButton(title, this);
        b->setToolTip(description);
        b->setMinimumHeight(34);
        connect(b, &QPushButton::clicked, this, [this, policy]() {
            m_policy = policy;
            accept();
        });
        choices->addWidget(b, choiceCount / 2, choiceCount % 2);
        ++choiceCount;
        if (preselect) {
            b->setDefault(true);
            b->setFocus();
        }
    };
    const QString all = total == 1 ? tr("el archivo") : tr("los %1 archivos").arg(total);
    addChoice(total == 1 ? tr("Reemplazar el archivo en el destino") : tr("Reemplazar los %1 archivos").arg(total),
              tr("Sobrescribe %1 existente(s) con el nuevo.").arg(total == 1 ? tr("el archivo") : tr("los archivos")),
              OverwritePolicy::Overwrite, false);
    addChoice(tr("Omitir %1").arg(all),
              isMove ? tr("No toca el destino; el origen se queda donde está.")
                     : tr("Deja el destino como está; no se copia nada."),
              OverwritePolicy::Skip, false);
    addChoice(tr("Conservar ambos"), tr("El nuevo se guarda con otro nombre: \"nombre (2).ext\". No se pierde nada."),
              OverwritePolicy::Rename, true);
    if (total > 1 || rel != Relation::Identical) {
        addChoice(tr("Reemplazar solo los más nuevos (%1 de %2)").arg(newer).arg(total),
                  tr("El resto (%1) se omite.").arg(total - newer), OverwritePolicy::OverwriteIfNewer, false);
    }

    layout->addLayout(choices);

    // Per-file detail stays one click away so the window itself stays small.
    if (total > 1) {
        auto* toggle = new QPushButton(tr("Mostrar los %1 archivos ▾").arg(total), this);
        toggle->setFlat(true);
        layout->addWidget(toggle, 0, Qt::AlignLeft);

        auto* table = new QTableWidget(total, 4, this);
        table->setHorizontalHeaderLabels({ tr("Archivo"), tr("Nuevo"), tr("Existente"), tr("Diferencia") });
        table->setEditTriggers(QAbstractItemView::NoEditTriggers);
        table->setSelectionBehavior(QAbstractItemView::SelectRows);
        table->setFocusPolicy(Qt::NoFocus);
        table->verticalHeader()->setVisible(false);
        table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
        for (int col = 1; col < 4; ++col)
            table->horizontalHeader()->setSectionResizeMode(col, QHeaderView::ResizeToContents);
        for (int row = 0; row < total; ++row) {
            const Conflict& c = conflicts.at(row);
            const auto desc = [](qint64 size, const QDateTime& m) {
                return QStringLiteral("%1  %2").arg(QLocale().formattedDataSize(size),
                                                    m.toString(QStringLiteral("yyyy-MM-dd HH:mm")));
            };
            table->setItem(row, 0, new QTableWidgetItem(c.name));
            table->setItem(row, 1, new QTableWidgetItem(desc(c.sourceSize, c.sourceModified)));
            table->setItem(row, 2, new QTableWidgetItem(desc(c.destSize, c.destModified)));
            table->setItem(row, 3, new QTableWidgetItem(relationText(c)));
        }
        table->setMinimumHeight(180);
        table->hide();
        layout->addWidget(table);
        connect(toggle, &QPushButton::clicked, this, [this, toggle, table, total]() {
            const bool show = !table->isVisible();
            table->setVisible(show);
            toggle->setText(show ? tr("Ocultar los %1 archivos ▴").arg(total) : tr("Mostrar los %1 archivos ▾").arg(total));
            if (show) {
                resize(std::max(width(), 760), height() + 200);
            } else {
                this->layout()->activate();
                adjustSize();
            }
        });
    }

    auto* cancel = new QPushButton(tr("Cancelar"), this);
    cancel->setAutoDefault(false);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    auto* bottom = new QHBoxLayout;
    bottom->addWidget(HelpDialog::addHelpButton(this, QStringLiteral("copy")));
    bottom->addStretch();
    bottom->addWidget(cancel);
    layout->addLayout(bottom);

    layout->setSpacing(6);
    setMinimumWidth(500);
    adjustSize();
}

} // namespace rc::ui
