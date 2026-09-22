// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/SearchDialog.h"

#include <QApplication>
#include <QDialogButtonBox>
#include <QDirIterator>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>

namespace rc::ui {

namespace {
// A synchronous, UI-thread search (with periodic processEvents() so the window stays
// responsive and Cancel-by-closing works) is a fine v1 scope cut for typical project
// trees; streaming/background search for huge filesystems is a later-phase concern,
// same tradeoff as DirectoryListing's synchronous enumeration.
constexpr int kMaxResults = 2000;
} // namespace

SearchDialog::SearchDialog(QString startDirectory, QWidget* parent)
    : QDialog(parent), m_startDirectory(std::move(startDirectory)) {
    setWindowTitle(tr("Buscar archivos (Alt+F7)"));
    resize(560, 420);

    m_patternEdit = new QLineEdit(this);
    m_patternEdit->setPlaceholderText(tr("*.txt, foto_*.jpg, informe*..."));
    m_patternEdit->setText(QStringLiteral("*"));
    connect(m_patternEdit, &QLineEdit::returnPressed, this, &SearchDialog::runSearch);

    m_searchButton = new QPushButton(tr("Buscar"), this);
    connect(m_searchButton, &QPushButton::clicked, this, &SearchDialog::runSearch);

    m_results = new QListWidget(this);
    connect(m_results, &QListWidget::itemDoubleClicked, this,
            [this]() { chooseResult(m_results->currentRow()); });

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::clicked, this, &QDialog::reject);

    auto* searchRow = new QHBoxLayout;
    searchRow->addWidget(m_patternEdit, 1);
    searchRow->addWidget(m_searchButton);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(new QLabel(tr("Patrón de nombre (busca desde %1 hacia abajo):").arg(m_startDirectory), this));
    layout->addLayout(searchRow);
    layout->addWidget(m_results, 1);
    layout->addWidget(buttons);
}

void SearchDialog::runSearch() {
    m_results->clear();
    const QString pattern = m_patternEdit->text().trimmed();
    if (pattern.isEmpty())
        return;

    QDirIterator it(m_startDirectory, { pattern }, QDir::Files | QDir::NoDotAndDotDot,
                     QDirIterator::Subdirectories);

    int count = 0;
    int sinceLastPump = 0;
    while (it.hasNext() && count < kMaxResults) {
        m_results->addItem(it.next());
        ++count;
        if (++sinceLastPump >= 50) {
            sinceLastPump = 0;
            QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
        }
    }
    if (count == kMaxResults)
        m_results->addItem(tr("(se detuvo en %1 resultados)").arg(kMaxResults));
    else if (count == 0)
        m_results->addItem(tr("Sin resultados."));
}

void SearchDialog::chooseResult(int row) {
    if (row < 0 || row >= m_results->count())
        return;
    const QFileInfo info(m_results->item(row)->text());
    if (!info.exists())
        return;
    m_chosenDirectory = info.absolutePath();
    m_chosenFileName = info.fileName();
    accept();
}

} // namespace rc::ui
