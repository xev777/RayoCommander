// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/SplashWindow.h"

#include <QApplication>
#include <QFrame>
#include <QIcon>
#include <QLabel>
#include <QPixmap>
#include <QPropertyAnimation>
#include <QScreen>
#include <QSequentialAnimationGroup>
#include <QTimer>
#include <QVBoxLayout>

namespace rc::ui {

SplashWindow::SplashWindow(QWidget* parent) : QWidget(parent) {
    setWindowFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool);
    setAttribute(Qt::WA_TranslucentBackground);
    setFixedSize(340, 210);
    setWindowOpacity(0.0);

    auto* panel = new QFrame(this);
    panel->setGeometry(rect());
    panel->setStyleSheet(QStringLiteral(
        "QFrame {"
        "  background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 #0000AA, stop:1 #00AAAA);"
        "  border: 2px solid white;"
        "  border-radius: 16px;"
        "}"));

    auto* iconLabel = new QLabel(panel);
    iconLabel->setPixmap(
        QPixmap(QStringLiteral(":/icons/app.png")).scaled(64, 64, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    iconLabel->setAlignment(Qt::AlignHCenter);
    iconLabel->setStyleSheet(QStringLiteral("background: transparent; border: none;"));

    auto* titleLabel = new QLabel(QStringLiteral("RayoCommander"), panel);
    titleLabel->setAlignment(Qt::AlignHCenter);
    titleLabel->setStyleSheet(QStringLiteral("color: white; font-size: 22px; font-weight: bold; background: transparent; border: none;"));

    auto* subtitleLabel = new QLabel(tr("Administrador de archivos de doble panel"), panel);
    subtitleLabel->setAlignment(Qt::AlignHCenter);
    subtitleLabel->setWordWrap(true);
    subtitleLabel->setStyleSheet(QStringLiteral("color: white; font-size: 11px; background: transparent; border: none;"));

    auto* authorLabel = new QLabel(tr("por Fernando Erazo"), panel);
    authorLabel->setAlignment(Qt::AlignHCenter);
    authorLabel->setStyleSheet(QStringLiteral("color: #DDEEFF; font-size: 10px; background: transparent; border: none;"));

    auto* layout = new QVBoxLayout(panel);
    layout->addStretch(1);
    layout->addWidget(iconLabel);
    layout->addWidget(titleLabel);
    layout->addWidget(subtitleLabel);
    layout->addWidget(authorLabel);
    layout->addStretch(1);

    if (QScreen* screen = QGuiApplication::primaryScreen()) {
        const QRect screenGeometry = screen->availableGeometry();
        move(screenGeometry.center() - rect().center());
    }
}

void SplashWindow::showThenClose(std::function<void()> onDone) {
    show();

    auto* fadeIn = new QPropertyAnimation(this, "windowOpacity");
    fadeIn->setDuration(250);
    fadeIn->setStartValue(0.0);
    fadeIn->setEndValue(1.0);

    auto* fadeOut = new QPropertyAnimation(this, "windowOpacity");
    fadeOut->setDuration(400);
    fadeOut->setStartValue(1.0);
    fadeOut->setEndValue(0.0);

    auto* group = new QSequentialAnimationGroup(this);
    group->addAnimation(fadeIn);
    group->addPause(700); // fade-in + hold + fade-out ~1.35 s: long enough to read, short enough not to delay work
    group->addAnimation(fadeOut);

    connect(group, &QSequentialAnimationGroup::finished, this, [this, onDone]() {
        close();
        onDone();
        deleteLater();
    });

    group->start(QAbstractAnimation::DeleteWhenStopped);
}

} // namespace rc::ui
