// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "share/ShareDiscovery.h"
#include "share/ShareReceiver.h"
#include "share/ShareStore.h"

#include <QObject>

class QWidget;

namespace rc::ui {

/// The "Enviar a otro equipo" machinery as the main window sees it: this device's identity and trusted
/// devices, the receiver (only listening while the user turned receiving on), device discovery, and the
/// prompts for what arrives (pairing code to show, "accept these files?", where they ended up).
class ShareService : public QObject {
    Q_OBJECT
public:
    explicit ShareService(QWidget* window);

    share::ShareStore& store() { return m_store; }
    share::ShareDiscovery& discovery() { return m_discovery; }

    bool receiving() const { return m_receiver.isListening(); }
    /// Turns receiving on or off (and remembers the choice). Returns false if the port could not be opened.
    bool setReceiving(bool on);

    /// Starts device discovery in listen-only mode if receiving is off, so the "Send to" list can fill.
    void beginBrowsing();
    /// Stops browsing when nothing needs it any more (receiving keeps discovery on).
    void endBrowsing();

signals:
    void statusMessage(const QString& text);
    /// Files arrived in `dir`; the panels showing it should refresh.
    void filesReceived(const QString& dir);

private:
    void onIncoming(share::ReceiverSession* session);

    QWidget* m_window;
    share::ShareStore m_store;
    share::ShareReceiver m_receiver;
    share::ShareDiscovery m_discovery;
    int m_browsers = 0;
};

} // namespace rc::ui
