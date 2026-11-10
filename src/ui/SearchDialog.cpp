// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/SearchDialog.h"
#include "ui/HelpDialog.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QPushButton>
#include <QStorageInfo>
#include <QTimer>
#include <QVBoxLayout>

namespace rc::ui {

namespace {
constexpr int kScopeCurrentFolder = 0;
constexpr int kScopeWholeComputer = 1;
constexpr int kScopeInstantIndex = 2;
} // namespace

SearchDialog::SearchDialog(QString startDirectory, filesystem::FileIndex* index, QWidget* parent)
    : QDialog(parent), m_startDirectory(std::move(startDirectory)), m_index(index) {
    setWindowTitle(tr("Buscar archivos (Alt+F7)"));
    setFixedSize(640, 520);

    // Its own full-width row, not a grid/form cell next to the pattern field -- a long
    // path here must never be able to steal width from the actual input controls (see
    // the class comment). Elided with the full path as a tooltip.
    m_scopeInfoLabel = new QLabel(this);
    m_scopeInfoLabel->setStyleSheet(QStringLiteral("font-style: italic;"));

    m_scopeCombo = new QComboBox(this);
    m_scopeCombo->addItem(tr("Carpeta actual"));
    m_scopeCombo->addItem(tr("Todo el equipo"));
    m_scopeCombo->setToolTip(
        tr("\"Todo el equipo\" busca en todas las unidades listas (discos internos, USB conectados...), "
           "una tras otra."));
    if (m_index) {
        m_scopeCombo->addItem(tr("Índice instantáneo (todo el equipo)"));
        m_scopeCombo->setItemData(kScopeInstantIndex,
                                  tr("Busca por nombre en un índice en memoria de los discos locales: los resultados aparecen "
                                     "al escribir. Es una instantánea: usa \"Reconstruir índice\" para incluir archivos nuevos."),
                                  Qt::ToolTipRole);
    }
    connect(m_scopeCombo, &QComboBox::currentIndexChanged, this, &SearchDialog::updateScopeLabel);

    m_patternEdit = new QLineEdit(this);
    m_patternEdit->setPlaceholderText(tr("*.txt; foto_*.jpg; informe*..."));
    m_patternEdit->setText(QStringLiteral("*"));
    connect(m_patternEdit, &QLineEdit::returnPressed, this, &SearchDialog::runSearch);
    m_instantTimer = new QTimer(this);
    m_instantTimer->setSingleShot(true);
    m_instantTimer->setInterval(120);
    connect(m_instantTimer, &QTimer::timeout, this, &SearchDialog::runInstantSearch);
    connect(m_patternEdit, &QLineEdit::textChanged, this, [this]() {
        if (m_index && m_scopeCombo->currentIndex() == kScopeInstantIndex)
            m_instantTimer->start(); // type-ahead: no Enter needed in the instant scope
    });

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

    auto* form = new QFormLayout;
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    form->addRow(tr("Buscar en:"), m_scopeCombo);
    form->addRow(tr("Nombre:"), patternRow);
    form->addRow(tr("Contiene texto:"), m_contentEdit);

    m_resultsList = new QListWidget(this);
    connect(m_resultsList, &QListWidget::itemDoubleClicked, this,
            [this]() { chooseResult(m_resultsList->currentRow()); });

    m_statusLabel = new QLabel(this);
    m_statusLabel->setFixedHeight(m_statusLabel->fontMetrics().height() + 4); // never grows the dialog

    m_openLocationButton = new QPushButton(tr("Abrir ubicación"), this);
    m_openLocationButton->setEnabled(false);
    connect(m_openLocationButton, &QPushButton::clicked, this, &SearchDialog::openLocationForCurrentRow);
    connect(m_resultsList, &QListWidget::currentRowChanged, this,
            [this](int row) { m_openLocationButton->setEnabled(row >= 0); });

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    buttons->addButton(HelpDialog::addHelpButton(this, QStringLiteral("search")), QDialogButtonBox::HelpRole);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    m_rebuildIndexButton = new QPushButton(tr("Reconstruir índice"), this);
    m_rebuildIndexButton->setVisible(false);
    m_rebuildIndexButton->setToolTip(tr("Vuelve a recorrer los discos locales para incluir archivos nuevos o movidos."));
    connect(m_rebuildIndexButton, &QPushButton::clicked, this, [this]() {
        if (m_index) {
            m_index->rebuild(filesystem::FileIndex::defaultRoots());
            updateIndexStatus();
        }
    });
    if (m_index) {
        connect(m_index, &filesystem::FileIndex::buildProgress, this, [this](qint64 n) {
            if (m_scopeCombo->currentIndex() == kScopeInstantIndex)
                m_statusLabel->setText(tr("Indexando… %1 elementos").arg(n));
        });
        connect(m_index, &filesystem::FileIndex::ready, this, [this]() {
            updateIndexStatus();
            if (m_scopeCombo->currentIndex() == kScopeInstantIndex)
                runInstantSearch();
        });
    }

    auto* bottomRow = new QHBoxLayout;
    bottomRow->addWidget(m_openLocationButton);
    bottomRow->addWidget(m_rebuildIndexButton);
    bottomRow->addStretch(1);
    bottomRow->addWidget(buttons);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(m_scopeInfoLabel);
    layout->addLayout(form);
    layout->addWidget(m_resultsList, 1);
    layout->addWidget(m_statusLabel);
    layout->addLayout(bottomRow);

    updateScopeLabel();
    m_patternEdit->setFocus();
}

SearchDialog::~SearchDialog() = default;

void SearchDialog::updateIndexStatus() {
    if (!m_index)
        return;
    if (m_index->isBuilding()) {
        m_statusLabel->setText(tr("Preparando el índice (cargándolo o indexando los discos locales)…"));
    } else if (m_index->hasData()) {
        m_statusLabel->setText(tr("Índice de %1: %2 elementos.")
                                   .arg(m_index->builtAt().toString(QStringLiteral("yyyy-MM-dd HH:mm")))
                                   .arg(m_index->entryCount()));
    } else {
        m_statusLabel->setText(tr("Aún no hay índice."));
    }
}

void SearchDialog::runInstantSearch() {
    if (!m_index || m_scopeCombo->currentIndex() != kScopeInstantIndex)
        return;
    if (!m_index->hasData()) {
        m_index->ensureAvailable(filesystem::FileIndex::defaultRoots()); // first use: load the saved one, or build
        updateIndexStatus();
        return;
    }
    m_index->touch(); // in use: postpones the automatic unload of the in-memory index
    const QString pattern = m_patternEdit->text().trimmed();
    m_results.clear();
    m_resultsList->clear();
    m_openLocationButton->setEnabled(false);
    if (pattern.isEmpty() || pattern == QLatin1String("*")) {
        updateIndexStatus();
        return;
    }
    QElapsedTimer timer;
    timer.start();
    const auto results = m_index->search(pattern, 2000);
    onResultsFound(results);
    m_statusLabel->setText(tr("%1 resultado(s) en %2 ms — índice de %3 (%4 elementos)%5")
                               .arg(results.size())
                               .arg(timer.elapsed())
                               .arg(m_index->builtAt().toString(QStringLiteral("yyyy-MM-dd HH:mm")))
                               .arg(m_index->entryCount())
                               .arg(results.size() >= 2000 ? tr(" — mostrando los primeros 2000") : QString()));
    if (results.isEmpty())
        m_resultsList->addItem(tr("Sin resultados."));
}

void SearchDialog::updateScopeLabel() {
    const bool instant = m_scopeCombo->currentIndex() == kScopeInstantIndex;
    m_contentEdit->setEnabled(!instant); // the index holds names only
    if (m_rebuildIndexButton)
        m_rebuildIndexButton->setVisible(instant);
    if (instant) {
        m_scopeInfoLabel->setText(tr("Buscando en: índice instantáneo (nombres de archivo de los discos locales) — escribe para buscar"));
        m_scopeInfoLabel->setToolTip(QString());
        updateIndexStatus();
        if (m_index)
            m_index->ensureAvailable(filesystem::FileIndex::defaultRoots());
        return;
    }
    QString text;
    if (m_scopeCombo->currentIndex() == kScopeWholeComputer) {
        text = tr("Buscando en: todo el equipo (todas las unidades listas)");
    } else {
        const QString elided =
            m_scopeInfoLabel->fontMetrics().elidedText(m_startDirectory, Qt::ElideMiddle, 600);
        text = tr("Buscando en: %1").arg(elided);
    }
    m_scopeInfoLabel->setText(text);
    m_scopeInfoLabel->setToolTip(m_startDirectory);
}

QStringList SearchDialog::resolveSearchRoots() const {
    if (m_scopeCombo->currentIndex() != kScopeWholeComputer)
        return { m_startDirectory };

    QStringList roots;
    for (const QStorageInfo& info : QStorageInfo::mountedVolumes()) {
        if (info.isValid() && info.isReady())
            roots << info.rootPath();
    }
    return roots;
}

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
    options.startDirectories = resolveSearchRoots();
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
