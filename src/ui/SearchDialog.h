// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "filesystem/FileIndex.h"
#include "filesystem/FileSearchEngine.h"

#include <QDialog>
#include <QVector>

#include <memory>

class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QTimer;

namespace rc::ui {

/// Alt+F7 "Find File": recursive filename (and optionally in-file text) search, backed
/// by a background filesystem::FileSearchEngine so a search over a big tree never freezes
/// the window -- the specific complaint about Windows' own search this was built to
/// answer. Double-click a result (or the "Abrir ubicación" button) jumps the active panel
/// there.
///
/// The dialog is a fixed size and every dynamic bit of text (the search-from location,
/// the "scanning: <path>" status) is elided rather than laid out as a plain label next to
/// an input field -- a long previously-searched path used to squeeze the actual pattern
/// field down to a couple of characters wide, since a QGridLayout/QFormLayout column
/// sizes itself to its widest cell.
class SearchDialog : public QDialog {
    Q_OBJECT
public:
    /// `index` (optional, owned by the caller) enables the "Índice instantáneo" scope: results appear
    /// as you type, from an in-memory snapshot of every file name on the local drives.
    explicit SearchDialog(QString startDirectory, filesystem::FileIndex* index = nullptr, QWidget* parent = nullptr);
    ~SearchDialog() override;

    /// Valid after the dialog is accepted (a result was double-clicked/opened).
    QString chosenDirectory() const { return m_chosenDirectory; }
    QString chosenFileName() const { return m_chosenFileName; }

private:
    void runSearch();
    /// Instant-index scope: query the index with the current text (debounced as you type).
    void runInstantSearch();
    void updateIndexStatus();
    void cancelSearch();
    void onResultsFound(QVector<filesystem::SearchResult> batch);
    void onScanning(const QString& currentDirectory);
    void onSearchFinished(int totalMatches, bool wasCancelled);
    void chooseResult(int row);
    void openLocationForCurrentRow();
    void updateScopeLabel();

    /// The folder(s) FileSearchEngine should actually walk for the currently selected
    /// scope -- one (the active panel's directory) for "Carpeta actual", one per ready
    /// volume for "Todo el equipo".
    QStringList resolveSearchRoots() const;

    QString m_startDirectory;
    filesystem::FileIndex* m_index = nullptr;
    QTimer* m_instantTimer = nullptr;
    QPushButton* m_rebuildIndexButton = nullptr;
    std::unique_ptr<filesystem::FileSearchEngine> m_engine;
    QVector<filesystem::SearchResult> m_results;

    QLabel* m_scopeInfoLabel;
    QComboBox* m_scopeCombo;
    QLineEdit* m_patternEdit;
    QLineEdit* m_contentEdit;
    QPushButton* m_searchButton;
    QPushButton* m_cancelButton;
    QPushButton* m_openLocationButton;
    QListWidget* m_resultsList;
    QLabel* m_statusLabel;

    QString m_chosenDirectory;
    QString m_chosenFileName;
};

} // namespace rc::ui
