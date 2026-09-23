// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "filesystem/FileSearchEngine.h"

#include <QDialog>
#include <QVector>

#include <memory>

class QCheckBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;

namespace rc::ui {

/// Alt+F7 "Find File": recursive filename (and optionally in-file text) search starting
/// at the active panel's current directory, backed by a background
/// filesystem::FileSearchEngine so a search over a big tree never freezes the window --
/// the specific complaint about Windows' own search this was built to answer. Double-click
/// a result (or the "Abrir ubicación" button) jumps the active panel there.
class SearchDialog : public QDialog {
    Q_OBJECT
public:
    explicit SearchDialog(QString startDirectory, QWidget* parent = nullptr);
    ~SearchDialog() override;

    /// Valid after the dialog is accepted (a result was double-clicked/opened).
    QString chosenDirectory() const { return m_chosenDirectory; }
    QString chosenFileName() const { return m_chosenFileName; }

private:
    void runSearch();
    void cancelSearch();
    void onResultsFound(QVector<filesystem::SearchResult> batch);
    void onScanning(const QString& currentDirectory);
    void onSearchFinished(int totalMatches, bool wasCancelled);
    void chooseResult(int row);
    void openLocationForCurrentRow();

    QString m_startDirectory;
    std::unique_ptr<filesystem::FileSearchEngine> m_engine;
    QVector<filesystem::SearchResult> m_results;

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
