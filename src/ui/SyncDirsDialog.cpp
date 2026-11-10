// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/SyncDirsDialog.h"
#include "ui/HelpDialog.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QHash>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLocale>
#include <QPushButton>
#include <QTableWidget>
#include <QThread>
#include <QVBoxLayout>

#include <memory>

namespace rc::ui {

using filesystem::SyncItem;
using filesystem::SyncStatus;

namespace {

enum Column { PathCol = 0, LeftCol, ActionCol, RightCol, ColCount };

QString describe(qint64 size, const QDateTime& modified) {
    if (!modified.isValid())
        return QString();
    return QStringLiteral("%1  %2").arg(QLocale().formattedDataSize(size),
                                         modified.toString(QStringLiteral("yyyy-MM-dd HH:mm")));
}

QString arrow(SyncStatus s) {
    switch (s) {
    case SyncStatus::OnlyLeft:
    case SyncStatus::LeftNewer:
        return QStringLiteral("→");
    case SyncStatus::OnlyRight:
    case SyncStatus::RightNewer:
        return QStringLiteral("←");
    case SyncStatus::Equal:
        return QStringLiteral("=");
    case SyncStatus::Conflict:
        return QStringLiteral("≠");
    }
    return {};
}

bool isActionable(SyncStatus s) {
    return s != SyncStatus::Equal && s != SyncStatus::Conflict;
}

} // namespace

SyncDirsDialog::SyncDirsDialog(const QString& leftRoot, const QString& rightRoot, QWidget* parent)
    : QDialog(parent), m_left(leftRoot), m_right(rightRoot) {
    setWindowTitle(tr("Sincronizar directorios"));
    resize(900, 560);

    auto* header = new QLabel(tr("Izquierda: %1\nDerecha: %2").arg(QDir::toNativeSeparators(m_left),
                                                                      QDir::toNativeSeparators(m_right)));
    header->setTextInteractionFlags(Qt::TextSelectableByMouse);

    m_table = new QTableWidget(0, ColCount, this);
    m_table->setHorizontalHeaderLabels({ tr("Archivo"), tr("Izquierda"), QString(), tr("Derecha") });
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->verticalHeader()->setVisible(false);
    m_table->horizontalHeader()->setSectionResizeMode(PathCol, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(LeftCol, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(ActionCol, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(RightCol, QHeaderView::ResizeToContents);

    m_showOnlyLeft = new QCheckBox(tr("Solo a la izquierda →"), this);
    m_showOnlyRight = new QCheckBox(tr("← Solo a la derecha"), this);
    m_showNewer = new QCheckBox(tr("Más nuevos"), this);
    m_showEqual = new QCheckBox(tr("Iguales / en conflicto"), this);
    for (QCheckBox* c : { m_showOnlyLeft, m_showOnlyRight, m_showNewer })
        c->setChecked(true);
    for (QCheckBox* c : { m_showOnlyLeft, m_showOnlyRight, m_showNewer, m_showEqual })
        connect(c, &QCheckBox::toggled, this, &SyncDirsDialog::applyFilters);

    auto* filters = new QHBoxLayout;
    for (QCheckBox* c : { m_showOnlyLeft, m_showOnlyRight, m_showNewer, m_showEqual })
        filters->addWidget(c);
    filters->addStretch();

    m_summary = new QLabel(this);

    auto* buttons = new QDialogButtonBox(this);
    auto* recompare = buttons->addButton(tr("Volver a comparar"), QDialogButtonBox::ActionRole);
    m_syncButton = buttons->addButton(tr("Sincronizar"), QDialogButtonBox::AcceptRole);
    buttons->addButton(QDialogButtonBox::Cancel);
    buttons->addButton(HelpDialog::addHelpButton(this, QStringLiteral("sync")), QDialogButtonBox::HelpRole);
    m_syncButton->setEnabled(false);
    m_syncButton->setToolTip(tr("Copia los archivos visibles en la dirección de la flecha. Nunca borra nada."));
    connect(recompare, &QPushButton::clicked, this, &SyncDirsDialog::startCompare);
    connect(buttons, &QDialogButtonBox::accepted, this, &SyncDirsDialog::acceptSync);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(header);
    layout->addLayout(filters);
    layout->addWidget(m_table, 1);
    layout->addWidget(m_summary);
    layout->addWidget(buttons);

    startCompare();
}

SyncDirsDialog::~SyncDirsDialog() {
    m_cancel->store(true); // a worker still walking when the dialog closes stops at its next entry
}

void SyncDirsDialog::startCompare() {
    if (m_comparing)
        return;
    m_comparing = true;
    m_cancel->store(false);
    m_syncButton->setEnabled(false);
    m_summary->setText(tr("Comparando…"));
    m_table->setRowCount(0);

    auto result = std::make_shared<QVector<SyncItem>>();
    QThread* thread = QThread::create(
        [result, left = m_left, right = m_right, cancel = m_cancel]() { *result = filesystem::compareTrees(left, right, cancel.get()); });
    connect(thread, &QThread::finished, thread, &QObject::deleteLater);
    // Queued onto `this` (the UI thread); if the dialog is destroyed first, Qt drops the
    // call -- and the destructor's m_cancel = true makes the worker exit promptly.
    connect(thread, &QThread::finished, this, [this, result]() {
        m_comparing = false;
        m_items = *result;
        populate();
    });
    thread->start();
}

void SyncDirsDialog::populate() {
    m_table->setRowCount(m_items.size());
    for (int row = 0; row < m_items.size(); ++row) {
        const SyncItem& item = m_items.at(row);
        m_table->setItem(row, PathCol, new QTableWidgetItem(item.relativePath));
        m_table->setItem(row, LeftCol, new QTableWidgetItem(describe(item.leftSize, item.leftModified)));
        auto* action = new QTableWidgetItem(arrow(item.status));
        action->setTextAlignment(Qt::AlignCenter);
        m_table->setItem(row, ActionCol, action);
        m_table->setItem(row, RightCol, new QTableWidgetItem(describe(item.rightSize, item.rightModified)));
    }
    applyFilters();
}

void SyncDirsDialog::applyFilters() {
    int visibleActionable = 0;
    for (int row = 0; row < m_items.size(); ++row) {
        bool show = false;
        switch (m_items.at(row).status) {
        case SyncStatus::OnlyLeft:
            show = m_showOnlyLeft->isChecked();
            break;
        case SyncStatus::OnlyRight:
            show = m_showOnlyRight->isChecked();
            break;
        case SyncStatus::LeftNewer:
        case SyncStatus::RightNewer:
            show = m_showNewer->isChecked();
            break;
        case SyncStatus::Equal:
        case SyncStatus::Conflict:
            show = m_showEqual->isChecked();
            break;
        }
        m_table->setRowHidden(row, !show);
        if (show && isActionable(m_items.at(row).status))
            ++visibleActionable;
    }
    m_summary->setText(m_comparing ? tr("Comparando…")
                                    : tr("%1 diferencia(s) por sincronizar (de %2 archivos listados).")
                                          .arg(visibleActionable)
                                          .arg(m_items.size()));
    m_syncButton->setEnabled(visibleActionable > 0);
}

void SyncDirsDialog::acceptSync() {
    // Group by (direction, destination folder) so each group is one CopyJob into one
    // directory -- CopyJob copies a flat list of sources into a single destination.
    QHash<QString, Transfer> groups;
    for (int row = 0; row < m_items.size(); ++row) {
        const SyncItem& item = m_items.at(row);
        if (m_table->isRowHidden(row) || !isActionable(item.status))
            continue;
        const bool toRight = item.status == SyncStatus::OnlyLeft || item.status == SyncStatus::LeftNewer;
        const QString& fromRoot = toRight ? m_left : m_right;
        const QString& toRoot = toRight ? m_right : m_left;
        const QString parent = item.relativePath.contains(QLatin1Char('/'))
                                   ? item.relativePath.left(item.relativePath.lastIndexOf(QLatin1Char('/')))
                                   : QString();
        const QString destinationDir = parent.isEmpty() ? toRoot : QDir(toRoot).filePath(parent);
        const QString key = QString::number(toRight) + QLatin1Char('|') + destinationDir;
        Transfer& group = groups[key];
        group.toRight = toRight;
        group.destinationDir = destinationDir;
        group.sources << QDir(fromRoot).filePath(item.relativePath);
    }
    m_transfers = groups.values().toVector();
    if (!m_transfers.isEmpty())
        accept();
}

} // namespace rc::ui
