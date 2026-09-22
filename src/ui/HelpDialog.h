// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDialog>

class QTabWidget;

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

private:
    QTabWidget* m_tabs;
};

} // namespace rc::ui
