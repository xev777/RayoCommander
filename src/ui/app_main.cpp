// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/MainWindow.h"
#include "ui/SplashWindow.h"

#include <QApplication>
#include <QIcon>
#include <QStyleFactory>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("RayoCommander"));
    QApplication::setOrganizationName(QStringLiteral("RayoCommander"));
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/icons/app.png")));
    // Fusion draws every dialog/button/menu the same flat, modern way on every platform,
    // instead of whatever native style happens to be installed -- makes the "Claro"
    // theme actually read as one cohesive, stylized skin rather than custom-painted
    // panels sitting inside mismatched native OS dialogs.
    if (QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion")))
        QApplication::setStyle(fusion);

    rc::ui::MainWindow window;

    auto* splash = new rc::ui::SplashWindow();
    splash->showThenClose([&window]() { window.show(); });

    return QApplication::exec();
}
