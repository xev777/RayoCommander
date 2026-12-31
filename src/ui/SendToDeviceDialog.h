// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "share/ShareSender.h"

#include <QDialog>
#include <QStringList>

class QLabel;
class QListWidget;
class QProgressBar;
class QPushButton;

namespace rc::ui {

class ShareService;

/// "Enviar a otro equipo": lists the devices heard on the network, sends the chosen files to the one
/// picked (asking for the pairing code the first time) and shows the progress.
class SendToDeviceDialog : public QDialog {
    Q_OBJECT
public:
    SendToDeviceDialog(ShareService* service, const QStringList& paths, QWidget* parent = nullptr);
    ~SendToDeviceDialog() override;

private:
    void refreshPeers();
    void startSending();
    void forgetSelected();
    void setBusy(bool busy);
    void updateButtons();

    ShareService* m_service;
    QStringList m_paths;
    QListWidget* m_list;
    QLabel* m_hint;
    QLabel* m_status;
    QProgressBar* m_bar;
    QPushButton* m_sendButton;
    QPushButton* m_forgetButton;
    QPushButton* m_closeButton;
    share::ShareSender* m_sender = nullptr;
};

} // namespace rc::ui
