// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/SplashWindow.h"

#include "operations/UpdateCheck.h"

#include <QApplication>
#include <QFrame>
#include <QIcon>
#include <QLabel>
#include <QPixmap>
#include <QProgressBar>
#include <QPropertyAnimation>
#include <QScreen>
#include <QSequentialAnimationGroup>
#include <QTimer>
#include <QVBoxLayout>

namespace rc::ui {

SplashWindow::SplashWindow(QWidget* parent) : QWidget(parent) {
    setWindowFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool);
    setAttribute(Qt::WA_TranslucentBackground);
    setFixedSize(460, 280);
    setWindowOpacity(0.0);

    // Same navy as the dark theme, with a soft blue glow at the top.
    auto* panel = new QFrame(this);
    panel->setGeometry(rect());
    panel->setStyleSheet(QStringLiteral(
        "QFrame {"
        "  background: qlineargradient(x1:0, y1:0, x2:0.8, y2:1, stop:0 #25458A, stop:0.45 #15203C, stop:1 #0E1526);"
        "  border: 1px solid #5B8DEF;"
        "  border-radius: 18px;"
        "}"));

    const QString plain = QStringLiteral("background: transparent; border: none;");

    auto* iconLabel = new QLabel(panel);
    iconLabel->setPixmap(
        QPixmap(QStringLiteral(":/icons/app.png")).scaled(84, 84, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    iconLabel->setAlignment(Qt::AlignHCenter);
    iconLabel->setStyleSheet(plain);

    auto* titleLabel = new QLabel(QStringLiteral("RayoCommander"), panel);
    titleLabel->setAlignment(Qt::AlignHCenter);
    titleLabel->setStyleSheet(QStringLiteral("color: white; font-size: 28px; font-weight: bold; ") + plain);

    auto* subtitleLabel = new QLabel(tr("Administrador de archivos de doble panel"), panel);
    subtitleLabel->setAlignment(Qt::AlignHCenter);
    subtitleLabel->setWordWrap(true);
    subtitleLabel->setStyleSheet(QStringLiteral("color: #D6DEEE; font-size: 13px; ") + plain);

    auto* taglineLabel = new QLabel(tr("Rápido · Seguro · Pensado para el teclado"), panel);
    taglineLabel->setAlignment(Qt::AlignHCenter);
    taglineLabel->setStyleSheet(QStringLiteral("color: #7AB0E8; font-size: 11px; letter-spacing: 1px; ") + plain);

    auto* authorLabel = new QLabel(tr("por Fernando Erazo · versión %1").arg(operations::currentVersion()), panel);
    authorLabel->setAlignment(Qt::AlignHCenter);
    authorLabel->setStyleSheet(QStringLiteral("color: #9AA8C4; font-size: 10px; ") + plain);

    // A thin bar that fills while the window prepares itself (timed to the splash's own length).
    m_bar = new QProgressBar(panel);
    m_bar->setRange(0, 100);
    m_bar->setTextVisible(false);
    m_bar->setFixedHeight(4);
    m_bar->setStyleSheet(QStringLiteral(
        "QProgressBar { background: #0E1526; border: none; border-radius: 2px; }"
        "QProgressBar::chunk { background: #5B8DEF; border-radius: 2px; }"));

    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(40, 20, 40, 22);
    layout->setSpacing(4);
    layout->addStretch(1);
    layout->addWidget(iconLabel);
    layout->addWidget(titleLabel);
    layout->addWidget(subtitleLabel);
    layout->addSpacing(4);
    layout->addWidget(taglineLabel);
    layout->addStretch(1);
    layout->addWidget(m_bar);
    layout->addSpacing(6);
    layout->addWidget(authorLabel);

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

    auto* fill = new QPropertyAnimation(m_bar, "value");
    fill->setDuration(950);
    fill->setStartValue(0);
    fill->setEndValue(100);
    fill->setEasingCurve(QEasingCurve::InOutQuad);

    auto* group = new QSequentialAnimationGroup(this);
    group->addAnimation(fadeIn);
    group->addAnimation(fill); // fade-in + hold + fade-out ~1.35 s: long enough to read, short enough not to delay work
    group->addAnimation(fadeOut);

    connect(group, &QSequentialAnimationGroup::finished, this, [this, onDone]() {
        close();
        onDone();
        deleteLater();
    });

    group->start(QAbstractAnimation::DeleteWhenStopped);
}

} // namespace rc::ui
