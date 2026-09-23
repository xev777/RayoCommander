// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/SearchDialog.h"

#include <QDialogButtonBox>
#include <QFileInfo>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QPushButton>
#include <QVBoxLayout>

namespace rc::ui {

SearchDialog::SearchDialog(QString startDirectory, QWidget* parent)
    : QDialog(parent), m_startDirectory(std::move(startDirectory)) {
    setWindowTitle(tr("Buscar archivos (Alt+F7)"));
    resize(640, 480);

    m_patternEdit = new QLineEdit(this);
    m_patternEdit->setPlaceholderText(tr("*.txt; foto_*.jpg; informe*..."));
    m_patternEdit->setText(QStringLiteral("*"));
    connect(m_patternEdit, &QLineEdit::returnPressed, this, &SearchDialog::runSearch);

    m_contentEdit = new QLineEdit(this);
    m_contentEdit->setPlaceholderText(tr("Opcional: texto que debe contener el archivo"));
    connect(m_contentEdit, &QLineEdit::returnPressed, this, &SearchDialog::runSearch);

    m_searchButton = new QPushButton(tr("Buscar"), this);
    connect(m_searchButton, &QPushButton::clicked, this, &SearchDialog::runSearch);
    m_cancelButton = new QPushButton(tr("Detener"), this);
    m_cancelButton->setEnabled(false);
    connect(m_cancelButton, &QPushButton::clicked, this, &SearchDialog::cancelSearch);

    auto* patternRow = new QHBoxLayout;
    patternRow->addWidget(m_patternEdit, 1);
    patternRow->addWidget(m_searchButton);
    patternRow->addWidget(m_cancelButton);

    m_resultsList = new QListWidget(this);
    connect(m_resultsList, &QListWidget::itemDoubleClicked, this,
            [this]() { chooseResult(m_resultsList->currentRow()); });

    m_statusLabel = new QLabel(this);

    m_openLocationButton = new QPushButton(tr("Abrir ubicación"), this);
    m_openLocationButton->setEnabled(false);
    connect(m_openLocationButton, &QPushButton::clicked, this, &SearchDialog::openLocationForCurrentRow);
    connect(m_resultsList, &QListWidget::currentRowChanged, this,
            [this](int row) { m_openLocationButton->setEnabled(row >= 0); });

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* bottomRow = new QHBoxLayout;
    bottomRow->addWidget(m_openLocationButton);
    bottomRow->addStretch(1);
    bottomRow->addWidget(buttons);

    auto* form = new QGridLayout;
    form->addWidget(new QLabel(tr("Nombre (busca desde %1 hacia abajo):").arg(m_startDirectory), this), 0, 0);
    form->addWidget(new QLabel(tr("Contiene texto:"), this), 1, 0);
    form->addLayout(patternRow, 0, 1);
    form->addWidget(m_contentEdit, 1, 1);

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addWidget(m_resultsList, 1);
    layout->addWidget(m_statusLabel);
    layout->addLayout(bottomRow);

    m_patternEdit->setFocus();
}

SearchDialog::~SearchDialog() = default;

void SearchDialog::runSearch() {
    const QString pattern = m_patternEdit->text().trimmed();
    if (pattern.isEmpty())
        return;

    m_engine.reset(); // destructor cancels + waits for any search already in progress
    m_results.clear();
    m_resultsList->clear();
    m_openLocationButton->setEnabled(false);
    m_statusLabel->setText(tr("Buscando..."));
    m_searchButton->setEnabled(false);
    m_cancelButton->setEnabled(true);

    filesystem::SearchOptions options;
    options.startDirectory = m_startDirectory;
    options.namePattern = pattern;
    options.contentText = m_contentEdit->text();

    m_engine = std::make_unique<filesystem::FileSearchEngine>(options, this);
    connect(m_engine.get(), &filesystem::FileSearchEngine::resultsFound, this, &SearchDialog::onResultsFound);
    connect(m_engine.get(), &filesystem::FileSearchEngine::scanning, this, &SearchDialog::onScanning);
    connect(m_engine.get(), &filesystem::FileSearchEngine::finished, this, &SearchDialog::onSearchFinished);
    m_engine->start();
}

void SearchDialog::cancelSearch() {
    if (m_engine)
        m_engine->cancel();
}

void SearchDialog::onResultsFound(QVector<filesystem::SearchResult> batch) {
    for (const auto& result : batch) {
        m_results.push_back(result);
        m_resultsList->addItem(
            tr("%1  (%2)").arg(result.path, QLocale().formattedDataSize(result.sizeBytes)));
    }
}

void SearchDialog::onScanning(const QString& currentDirectory) {
    m_statusLabel->setText(tr("Buscando en: %1  (%2 resultado(s))")
                                .arg(m_statusLabel->fontMetrics().elidedText(currentDirectory, Qt::ElideMiddle, 500))
                                .arg(m_results.size()));
}

void SearchDialog::onSearchFinished(int totalMatches, bool wasCancelled) {
    m_searchButton->setEnabled(true);
    m_cancelButton->setEnabled(false);
    m_statusLabel->setText(wasCancelled ? tr("Detenido -- %1 resultado(s).").arg(totalMatches)
                                         : tr("Completado -- %1 resultado(s).").arg(totalMatches));
    if (totalMatches == 0)
        m_resultsList->addItem(tr("Sin resultados."));
}

void SearchDialog::chooseResult(int row) {
    if (row < 0 || row >= m_results.size())
        return;
    const QFileInfo info(m_results.at(row).path);
    if (!info.exists())
        return;
    m_chosenDirectory = info.absolutePath();
    m_chosenFileName = info.fileName();
    accept();
}

void SearchDialog::openLocationForCurrentRow() {
    chooseResult(m_resultsList->currentRow());
}

} // namespace rc::ui
