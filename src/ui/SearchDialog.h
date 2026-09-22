// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDialog>

class QLineEdit;
class QListWidget;
class QPushButton;

namespace rc::ui {

/// Alt+F7 "Find File": recursive filename search (wildcards, e.g. "*.txt") starting at
/// the active panel's current directory. Double-click a result to jump there.
class SearchDialog : public QDialog {
    Q_OBJECT
public:
    explicit SearchDialog(QString startDirectory, QWidget* parent = nullptr);

    /// Valid after the dialog is accepted (a result was double-clicked/Enter-ed).
    QString chosenDirectory() const { return m_chosenDirectory; }
    QString chosenFileName() const { return m_chosenFileName; }

private:
    void runSearch();
    void chooseResult(int row);

    QString m_startDirectory;
    QLineEdit* m_patternEdit;
    QPushButton* m_searchButton;
    QListWidget* m_results;
    QString m_chosenDirectory;
    QString m_chosenFileName;
};

} // namespace rc::ui
