// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/CommandPaletteDialog.h"

#include <QKeyEvent>
#include <QLineEdit>
#include <QListWidget>
#include <QVBoxLayout>

#include <algorithm>

namespace rc::ui {

namespace {
constexpr int kCommandIdRole = Qt::UserRole;
}

CommandPaletteDialog::CommandPaletteDialog(QVector<CommandPaletteEntry> entries, QWidget* parent)
    : QDialog(parent), m_entries(std::move(entries)) {
    setWindowTitle(tr("Paleta de comandos"));
    setFixedSize(480, 420);

    std::sort(m_entries.begin(), m_entries.end(),
              [](const CommandPaletteEntry& a, const CommandPaletteEntry& b) { return a.label < b.label; });

    m_searchEdit = new QLineEdit(this);
    m_searchEdit->setPlaceholderText(tr("Escribe para buscar un comando..."));
    m_searchEdit->installEventFilter(this);

    m_list = new QListWidget(this);

    connect(m_searchEdit, &QLineEdit::textChanged, this, &CommandPaletteDialog::updateFilter);
    connect(m_list, &QListWidget::itemActivated, this, [this](QListWidgetItem*) { acceptCurrent(); });

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(m_searchEdit);
    layout->addWidget(m_list, 1);

    updateFilter(QString());
    m_searchEdit->setFocus();
}

bool CommandPaletteDialog::eventFilter(QObject* watched, QEvent* event) {
    // The search box owns keyboard focus the whole time (so typing "just works"), so
    // Up/Down/Enter have to be forwarded here to the list instead of it ever taking focus
    // itself -- the usual command-palette UX in every editor that has one.
    if (watched == m_searchEdit && event->type() == QEvent::KeyPress) {
        auto* keyEvent = static_cast<QKeyEvent*>(event);
        if (keyEvent->key() == Qt::Key_Down || keyEvent->key() == Qt::Key_Up) {
            const int count = m_list->count();
            if (count > 0) {
                int row = m_list->currentRow();
                row = keyEvent->key() == Qt::Key_Down ? qMin(row + 1, count - 1) : qMax(row - 1, 0);
                m_list->setCurrentRow(row);
            }
            return true;
        }
        if (keyEvent->key() == Qt::Key_Return || keyEvent->key() == Qt::Key_Enter) {
            acceptCurrent();
            return true;
        }
    }
    return QDialog::eventFilter(watched, event);
}

void CommandPaletteDialog::updateFilter(const QString& text) {
    m_list->clear();
    for (const CommandPaletteEntry& entry : std::as_const(m_entries)) {
        if (!text.isEmpty() && !entry.label.contains(text, Qt::CaseInsensitive))
            continue;
        const QString display =
            entry.shortcutHint.isEmpty() ? entry.label : tr("%1  (%2)").arg(entry.label, entry.shortcutHint);
        auto* item = new QListWidgetItem(display, m_list);
        item->setData(kCommandIdRole, static_cast<int>(entry.command));
    }
    if (m_list->count() > 0)
        m_list->setCurrentRow(0);
}

void CommandPaletteDialog::acceptCurrent() {
    QListWidgetItem* item = m_list->currentItem();
    if (!item)
        return;
    m_chosenCommand = static_cast<core::CommandId>(item->data(kCommandIdRole).toInt());
    accept();
}

} // namespace rc::ui
