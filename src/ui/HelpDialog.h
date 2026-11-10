// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDialog>

class QListWidget;
class QPushButton;
class QTabWidget;
class QTextBrowser;

namespace rc::ui {

/// F1: a tabbed "Ayuda" (keybinding cheat sheet) / "Acerca de" (version, license,
/// credits) dialog. Norton Commander's F1 was genuinely Help, not an About box, so
/// bundling both under one F1-reachable dialog keeps that mapping honest while still
/// giving About a home -- rather than inventing a second, unbound F-key for it.
class HelpDialog : public QDialog {
    Q_OBJECT
public:
    enum Tab { AyudaTab = 0, AcercaDeTab = 1 };

    explicit HelpDialog(QWidget* parent = nullptr);

    void showTab(Tab tab);
    void showTopic(const QString& id); ///< select a help topic by its HelpContent id

    /// Opens the help window at a topic (modal).
    static void openTopic(QWidget* parent, const QString& topicId);
    /// A small "?" button (and the F1 key) for `owner` that opens the help at `topicId`.
    /// The caller puts the returned button wherever fits the dialog's layout.
    static QPushButton* addHelpButton(QDialog* owner, const QString& topicId);

private:
    QTabWidget* m_tabs;
    QListWidget* m_topicList;
    QTextBrowser* m_browser;
};

} // namespace rc::ui
