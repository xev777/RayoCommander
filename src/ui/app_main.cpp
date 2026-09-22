// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/MainWindow.h"

#include <QApplication>
#include <QIcon>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("RayoCommander"));
    QApplication::setOrganizationName(QStringLiteral("RayoCommander"));
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/icons/app.ico")));

    rc::ui::MainWindow window;
    window.show();

    return QApplication::exec();
}
