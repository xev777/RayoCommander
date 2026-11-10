// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/HelpDialog.h"

#include "ui/HelpContent.h"
#include <QHBoxLayout>
#include <QListWidget>
#include <QPushButton>
#include <QShortcut>

#include <QApplication>
#include <QDialogButtonBox>
#include <QIcon>
#include <QLabel>
#include <QPixmap>
#include <QTabWidget>
#include <QTextBrowser>
#include <QVBoxLayout>

namespace rc::ui {

namespace {

QWidget* buildAcercaDeTab(QWidget* parent) {
    auto* layout = new QVBoxLayout(parent);

    auto* iconLabel = new QLabel(parent);
    iconLabel->setPixmap(
        QPixmap(QStringLiteral(":/icons/app.png")).scaled(64, 64, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    iconLabel->setAlignment(Qt::AlignHCenter);
    layout->addWidget(iconLabel);

    auto* title = new QLabel(QStringLiteral("<h2>RayoCommander</h2>"), parent);
    title->setAlignment(Qt::AlignHCenter);
    layout->addWidget(title);

    auto* body = new QLabel(parent);
    body->setAlignment(Qt::AlignHCenter);
    body->setOpenExternalLinks(true);
    body->setTextFormat(Qt::RichText);
    body->setText(QObject::tr(
        "<p>Versión 1.0.0</p>"
        "<p>Administrador de archivos de doble panel, inspirado en Norton Commander 5.51.</p>"
        "<p><b>Autor y dirección del proyecto:</b> Fernando Erazo<br>"
        "<b>Desarrollo asistido por IA:</b> Claude (Anthropic)<br>"
        "© 2026 Fernando Erazo</p>"
        "<p>Licencia <a href=\"https://www.gnu.org/licenses/gpl-3.0.html\">GPLv3</a> — "
        "<a href=\"https://github.com/xev777/RayoCommander\">github.com/xev777/RayoCommander</a></p>"
        "<p>Compilado con Qt %1.</p>"
        "<p>Tema Clásico: fuente "
        "<a href=\"https://int10h.org/oldschool-pc-fonts/\">Px437 IBM VGA 8x16</a> "
        "(VileR / int10h.org, CC BY-SA 4.0).</p>"
        "<p>Gracias a: <a href=\"https://www.qt.io/\">Qt</a> (interfaz), "
        "<a href=\"https://curl.se/\">curl</a> (FTP/FTPS), "
        "<a href=\"https://www.libarchive.org/\">libarchive/bsdtar</a> (7z, tar, rar), "
        "<a href=\"https://www.openssh.com/\">OpenSSH</a> (SFTP) y "
        "<a href=\"https://github.com/catchorg/Catch2\">Catch2</a> (pruebas).</p>")
        .arg(QStringLiteral(QT_VERSION_STR)));
    layout->addWidget(body);
    layout->addStretch(1);

    return parent;
}

} // namespace

HelpDialog::HelpDialog(QWidget* parent) : QDialog(parent) {
    setWindowTitle(tr("Ayuda"));
    resize(780, 560);

    // "Ayuda" tab: topic list on the left, text on the right. Content lives in HelpContent.cpp.
    auto* helpPage = new QWidget(this);
    m_topicList = new QListWidget(helpPage);
    m_topicList->setMaximumWidth(230);
    m_browser = new QTextBrowser(helpPage);
    m_browser->setOpenExternalLinks(true);
    for (const HelpTopic& topic : helpTopics()) {
        auto* item = new QListWidgetItem(topic.title, m_topicList);
        item->setData(Qt::UserRole, topic.id);
        item->setToolTip(topic.summary);
    }
    connect(m_topicList, &QListWidget::currentRowChanged, this, [this](int row) {
        if (row < 0)
            return;
        const HelpTopic topic = helpTopic(m_topicList->item(row)->data(Qt::UserRole).toString());
        m_browser->setHtml(QStringLiteral("<h2>%1</h2><p><i>%2</i></p>%3")
                               .arg(topic.title.toHtmlEscaped(), topic.summary.toHtmlEscaped(), topic.html));
    });
    auto* helpLayout = new QHBoxLayout(helpPage);
    helpLayout->addWidget(m_topicList);
    helpLayout->addWidget(m_browser, 1);
    m_topicList->setCurrentRow(0);

    m_tabs = new QTabWidget(this);
    m_tabs->addTab(helpPage, tr("Ayuda"));
    m_tabs->addTab(buildAcercaDeTab(new QWidget(m_tabs)), tr("Acerca de"));

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::accept);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(m_tabs);
    layout->addWidget(buttons);
}

void HelpDialog::showTab(Tab tab) {
    m_tabs->setCurrentIndex(static_cast<int>(tab));
}

void HelpDialog::showTopic(const QString& id) {
    m_tabs->setCurrentIndex(AyudaTab);
    for (int row = 0; row < m_topicList->count(); ++row) {
        if (m_topicList->item(row)->data(Qt::UserRole).toString() == id) {
            m_topicList->setCurrentRow(row);
            return;
        }
    }
}

void HelpDialog::openTopic(QWidget* parent, const QString& id) {
    HelpDialog dialog(parent);
    dialog.showTopic(id);
    dialog.exec();
}

QPushButton* HelpDialog::addHelpButton(QDialog* owner, const QString& topicId) {
    auto* button = new QPushButton(tr("?"), owner);
    button->setFixedWidth(30);
    button->setAutoDefault(false);
    button->setToolTip(tr("Ayuda sobre esta ventana (F1)"));
    const auto open = [owner, topicId]() { openTopic(owner, topicId); };
    connect(button, &QPushButton::clicked, owner, open);
    auto* shortcut = new QShortcut(QKeySequence(Qt::Key_F1), owner);
    connect(shortcut, &QShortcut::activated, owner, open);
    return button;
}

} // namespace rc::ui
