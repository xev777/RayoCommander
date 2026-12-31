// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/SendToDeviceDialog.h"
#include "ui/ShareService.h"

#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QVBoxLayout>

namespace rc::ui {

using namespace rc::share;

namespace {
constexpr int kPeerRole = Qt::UserRole + 1;
}

SendToDeviceDialog::SendToDeviceDialog(ShareService* service, const QStringList& paths, QWidget* parent)
    : QDialog(parent), m_service(service), m_paths(paths) {
    setWindowTitle(tr("Enviar a otro equipo"));
    setMinimumWidth(460);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(new QLabel(tr("Enviar %1 elemento(s) a:").arg(paths.size())));
    m_list = new QListWidget(this);
    m_list->setMinimumHeight(140);
    layout->addWidget(m_list);
    m_hint = new QLabel(tr("No se ve ningún equipo. En el otro equipo abre Comandos → «Recibir archivos de otros equipos» "
                           "y comprueba que los dos están en la misma red."),
                        this);
    m_hint->setWordWrap(true);
    layout->addWidget(m_hint);

    m_bar = new QProgressBar(this);
    m_bar->setRange(0, 100);
    m_bar->setVisible(false);
    layout->addWidget(m_bar);
    m_status = new QLabel(this);
    m_status->setWordWrap(true);
    layout->addWidget(m_status);

    auto* buttons = new QHBoxLayout;
    m_forgetButton = new QPushButton(tr("Olvidar emparejamiento"), this);
    m_forgetButton->setToolTip(tr("Quita a este equipo de tus equipos de confianza: la próxima vez pedirá un código."));
    m_sendButton = new QPushButton(tr("Enviar"), this);
    m_sendButton->setDefault(true);
    m_closeButton = new QPushButton(tr("Cerrar"), this);
    buttons->addWidget(m_forgetButton);
    buttons->addStretch();
    buttons->addWidget(m_sendButton);
    buttons->addWidget(m_closeButton);
    layout->addLayout(buttons);

    connect(m_sendButton, &QPushButton::clicked, this, &SendToDeviceDialog::startSending);
    connect(m_forgetButton, &QPushButton::clicked, this, &SendToDeviceDialog::forgetSelected);
    connect(m_closeButton, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_list, &QListWidget::itemSelectionChanged, this, &SendToDeviceDialog::updateButtons);
    connect(m_list, &QListWidget::itemDoubleClicked, this, &SendToDeviceDialog::startSending);
    connect(&m_service->discovery(), &ShareDiscovery::peersChanged, this, &SendToDeviceDialog::refreshPeers);

    m_service->beginBrowsing();
    refreshPeers();
}

SendToDeviceDialog::~SendToDeviceDialog() {
    if (m_sender) {
        m_sender->disconnect(this); // closing the window must not pop a "cancelled" warning
        m_sender->cancel();
    }
    m_service->endBrowsing();
}

void SendToDeviceDialog::refreshPeers() {
    const QString selectedId = m_list->currentItem() ? m_list->currentItem()->data(kPeerRole).toString() : QString();
    m_list->clear();
    for (const DiscoveredPeer& peer : m_service->discovery().peers()) {
        auto* item = new QListWidgetItem(
            tr("%1 — %2%3").arg(peer.name, peer.address.toString(), peer.paired ? tr("  (emparejado)") : QString()),
            m_list);
        item->setData(kPeerRole, peer.id);
        if (peer.id == selectedId)
            m_list->setCurrentItem(item);
    }
    if (!m_list->currentItem() && m_list->count() > 0)
        m_list->setCurrentRow(0);
    m_hint->setVisible(m_list->count() == 0);
    updateButtons();
}

void SendToDeviceDialog::updateButtons() {
    const bool has = m_list->currentItem() != nullptr;
    m_sendButton->setEnabled(has && !m_sender);
    bool paired = false;
    if (has)
        paired = m_service->store().findPeer(m_list->currentItem()->data(kPeerRole).toString());
    m_forgetButton->setEnabled(paired && !m_sender);
}

void SendToDeviceDialog::setBusy(bool busy) {
    m_list->setEnabled(!busy);
    m_bar->setVisible(busy);
    if (!busy)
        m_sender = nullptr;
    updateButtons();
}

void SendToDeviceDialog::forgetSelected() {
    if (!m_list->currentItem())
        return;
    const QString id = m_list->currentItem()->data(kPeerRole).toString();
    m_service->store().removePeer(id);
    m_status->setText(tr("Emparejamiento olvidado."));
    refreshPeers();
}

void SendToDeviceDialog::startSending() {
    if (m_sender || !m_list->currentItem())
        return;
    const QString id = m_list->currentItem()->data(kPeerRole).toString();
    DiscoveredPeer target;
    bool found = false;
    for (const DiscoveredPeer& peer : m_service->discovery().peers()) {
        if (peer.id == id) {
            target = peer;
            found = true;
        }
    }
    if (!found) {
        m_status->setText(tr("Ese equipo ya no responde."));
        return;
    }

    m_sender = new ShareSender(&m_service->store(), this);
    m_bar->setValue(0);
    setBusy(true);
    m_sendButton->setEnabled(false);
    m_status->setText(tr("Conectando con «%1»…").arg(target.name));

    ShareSender* sender = m_sender;
    connect(sender, &ShareSender::codeRequested, this, [this, sender](const QString& name) {
        m_status->setText(tr("«%1» pide un código de emparejamiento.").arg(name));
        bool ok = false;
        const QString code = QInputDialog::getText(
            this, tr("Emparejar con «%1»").arg(name),
            tr("Escribe el código que aparece ahora en la pantalla de «%1»\n(solo se pide la primera vez):").arg(name),
            QLineEdit::Normal, QString(), &ok);
        if (ok && !code.trimmed().isEmpty())
            sender->provideCode(code);
        else
            sender->cancel();
    });
    connect(sender, &ShareSender::awaitingAcceptance, this, [this](const QString& name) {
        m_status->setText(tr("Esperando a que «%1» acepte los archivos…").arg(name));
    });
    connect(sender, &ShareSender::progress, this, [this](qint64 done, qint64 total, const QString& file) {
        m_bar->setValue(total > 0 ? int(done * 100 / total) : 0);
        m_status->setText(tr("Enviando — %1").arg(file));
    });
    connect(sender, &ShareSender::finished, this, [this, sender](bool ok, const QString& message) {
        m_status->setText(message);
        m_bar->setValue(ok ? 100 : m_bar->value());
        sender->deleteLater();
        setBusy(false);
        if (!ok)
            QMessageBox::warning(this, tr("Enviar a otro equipo"), message);
    });
    sender->start(target.address, target.port, target.id, target.name, m_paths);
}

} // namespace rc::ui
