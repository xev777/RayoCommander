// SPDX-License-Identifier: GPL-3.0-or-later
// "Enviar a otro equipo": crypto helpers, frame channel, path safety and full loopback transfers
// (pairing, trusted transfer, wrong code, rejection, discovery) between two stores in one process.
#include <catch2/catch_test_macros.hpp>

#include "share/ShareChannel.h"
#include "share/ShareCrypto.h"
#include "share/ShareDiscovery.h"
#include "share/ShareReceiver.h"
#include "share/ShareSender.h"
#include "share/ShareStore.h"
#include "share/ShareTransfer.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTcpServer>
#include <QTemporaryDir>
#include <QThread>

#include <functional>
#include <memory>

using namespace rc::share;

namespace {

struct TestApp {
    int argc = 1;
    char arg0[8] = "rc_test";
    char* argv[1] = { arg0 };
    std::unique_ptr<QCoreApplication> app;
    TestApp() {
        if (!QCoreApplication::instance())
            app = std::make_unique<QCoreApplication>(argc, argv);
    }
};

bool waitFor(const std::function<bool()>& condition, int timeoutMs = 8000) {
    QElapsedTimer timer;
    timer.start();
    while (!condition() && timer.elapsed() < timeoutMs) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        QThread::msleep(2);
    }
    return condition();
}

QByteArray readAll(const QString& path) {
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

void writeFile(const QString& path, const QByteArray& data) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    REQUIRE(f.open(QIODevice::WriteOnly));
    f.write(data);
}

QByteArray patterned(int size) {
    QByteArray data(size, Qt::Uninitialized);
    for (int i = 0; i < size; ++i)
        data[i] = static_cast<char>((i * 31 + 7) & 0xff);
    return data;
}

/// Two devices, each with its own settings file, and a receiver listening on the second one.
struct Pair {
    QTemporaryDir dir;
    ShareStore sender{ dir.filePath(QStringLiteral("sender.ini")) };
    ShareStore receiver{ dir.filePath(QStringLiteral("receiver.ini")) };
    ShareReceiver server{ &receiver };
    QString received = dir.filePath(QStringLiteral("received"));
    QString code;
    QVector<ReceiverSession*> sessions;

    Pair() {
        sender.setDeviceName(QStringLiteral("Emisor"));
        receiver.setDeviceName(QStringLiteral("Receptor"));
        REQUIRE(server.start());
        QObject::connect(&server, &ShareReceiver::incomingSession, [this](ReceiverSession* s) {
            sessions.push_back(s);
            QObject::connect(s, &ReceiverSession::pairingCode, [this](const QString&, const QString& c) { code = c; });
        });
    }
};

} // namespace

TEST_CASE("pairing codes are readable, normalised and unique", "[share]") {
    const QString a = generatePairingCode();
    const QString b = generatePairingCode();
    REQUIRE(a.size() == 9);
    CHECK(a.at(4) == QLatin1Char('-'));
    CHECK(a != b);
    for (const QChar c : normalizePairingCode(a))
        CHECK(QStringLiteral("23456789ABCDEFGHJKMNPQRSTUVWXYZ").contains(c));
    CHECK(normalizePairingCode(QStringLiteral(" ab cd-ef gh ")) == QStringLiteral("ABCDEFGH"));
}

TEST_CASE("both sides derive the same secret, and any change breaks it", "[share]") {
    const QByteArray nc = randomBytes(16), ns = randomBytes(16);
    const QByteArray s1 = pairingSecret(QStringLiteral("ABCD-EFGH"), nc, ns, QStringLiteral("c"), QStringLiteral("s"));
    CHECK(s1 == pairingSecret(QStringLiteral("abcd efgh"), nc, ns, QStringLiteral("c"), QStringLiteral("s")));
    CHECK(s1 != pairingSecret(QStringLiteral("ABCD-EFGJ"), nc, ns, QStringLiteral("c"), QStringLiteral("s")));
    CHECK(s1 != pairingSecret(QStringLiteral("ABCD-EFGH"), randomBytes(16), ns, QStringLiteral("c"), QStringLiteral("s")));
    CHECK(sessionKey(s1, nc, ns, QStringLiteral("c"), QStringLiteral("s")) !=
          sessionKey(s1, nc, randomBytes(16), QStringLiteral("c"), QStringLiteral("s")));
    CHECK(constantTimeEqual(s1, s1));
    CHECK_FALSE(constantTimeEqual(s1, s1.left(31)));
}

TEST_CASE("relative paths: only clean ones are accepted", "[share]") {
    CHECK(isSafeRelativePath(QStringLiteral("a.txt")));
    CHECK(isSafeRelativePath(QStringLiteral("folder/sub/file name.txt")));
    CHECK_FALSE(isSafeRelativePath(QString()));
    CHECK_FALSE(isSafeRelativePath(QStringLiteral("../evil.txt")));
    CHECK_FALSE(isSafeRelativePath(QStringLiteral("a/../../evil.txt")));
    CHECK_FALSE(isSafeRelativePath(QStringLiteral("/etc/passwd")));
    CHECK_FALSE(isSafeRelativePath(QStringLiteral("C:/Windows/evil.dll")));
    CHECK_FALSE(isSafeRelativePath(QStringLiteral("a\\b.txt")));
    CHECK_FALSE(isSafeRelativePath(QStringLiteral("a//b.txt")));
    CHECK_FALSE(isSafeRelativePath(QStringLiteral("a/./b.txt")));
    CHECK_FALSE(isSafeRelativePath(QStringLiteral("CON")));
    CHECK_FALSE(isSafeRelativePath(QStringLiteral("dir/nul.txt")));
    CHECK_FALSE(isSafeRelativePath(QStringLiteral("dir/com1.tar.gz")));
    CHECK_FALSE(isSafeRelativePath(QStringLiteral("name.")));
    CHECK_FALSE(isSafeRelativePath(QStringLiteral("name ")));
    CHECK_FALSE(isSafeRelativePath(QStringLiteral("bad\x01name")));
    CHECK(isSafeRelativePath(QStringLiteral("console.txt")));
}

TEST_CASE("an offer with an unsafe path is refused", "[share]") {
    QVector<ShareFile> files = { { QStringLiteral("ok.txt"), 3, QString() }, { QStringLiteral("../x"), 1, QString() } };
    QVector<ShareFile> parsed;
    qint64 total = 0;
    QString error;
    CHECK_FALSE(decodeOffer(encodeOffer(files), &parsed, &total, &error));
    CHECK_FALSE(error.isEmpty());

    files.removeLast();
    REQUIRE(decodeOffer(encodeOffer(files), &parsed, &total, &error));
    CHECK(total == 3);
    CHECK(parsed.size() == 1);
}

TEST_CASE("secure channel: tagged frames travel and a wrong key is detected", "[share]") {
    TestApp app;
    QTcpServer server;
    REQUIRE(server.listen(QHostAddress::LocalHost, 0));
    auto* clientSocket = new QTcpSocket;
    clientSocket->connectToHost(QHostAddress::LocalHost, server.serverPort());
    REQUIRE(waitFor([&]() { return server.hasPendingConnections(); }));
    SecureChannel client(clientSocket);
    SecureChannel peer(server.nextPendingConnection());

    QVector<QByteArray> got;
    QString error;
    QObject::connect(&peer, &SecureChannel::frame, [&](FrameType, const QByteArray& p) { got.push_back(p); });
    QObject::connect(&peer, &SecureChannel::protocolError, [&](const QString& e) { error = e; });

    client.send(FrameType::Hello, "plain");
    REQUIRE(waitFor([&]() { return got.size() == 1; }));
    CHECK(got[0] == "plain");

    client.setKey(QByteArray(32, 'k'));
    peer.setKey(QByteArray(32, 'k'));
    client.send(FrameType::FileData, "secret-1");
    client.send(FrameType::FileData, "secret-2");
    REQUIRE(waitFor([&]() { return got.size() == 3; }));
    CHECK(got[2] == "secret-2");

    peer.setKey(QByteArray(32, 'x')); // the keys no longer agree
    client.send(FrameType::FileData, "forged");
    REQUIRE(waitFor([&]() { return !error.isEmpty(); }));
    CHECK(got.size() == 3);
}

TEST_CASE("pairing then a transfer of files and folders, and later a trusted one without a code", "[share]") {
    TestApp app;
    Pair pair;
    QTemporaryDir src;
    const QByteArray big = patterned(3 * 1024 * 1024 + 123);
    writeFile(src.filePath(QStringLiteral("one.txt")), "hello");
    writeFile(src.filePath(QStringLiteral("tree/big.bin")), big);
    writeFile(src.filePath(QStringLiteral("tree/deep/empty.dat")), QByteArray());

    // ---- first transfer: the devices are not paired yet
    ShareSender s1(&pair.sender);
    bool codeAsked = false, accepted = false, done = false, ok = false;
    QString message;
    QObject::connect(&s1, &ShareSender::codeRequested, [&](const QString&) {
        codeAsked = true;
        REQUIRE_FALSE(pair.code.isEmpty());
        s1.provideCode(pair.code.toLower()); // typing in lower case must work too
    });
    QObject::connect(&s1, &ShareSender::finished, [&](bool o, const QString& m) { done = true; ok = o; message = m; });
    s1.start(QHostAddress::LocalHost, pair.server.port(), pair.receiver.deviceId(), QStringLiteral("Receptor"),
             { src.filePath(QStringLiteral("one.txt")), src.filePath(QStringLiteral("tree")) });

    REQUIRE(waitFor([&]() { return !pair.sessions.isEmpty(); }));
    ReceiverSession* session = pair.sessions.first();
    QObject::connect(session, &ReceiverSession::offerReceived, [&](const QString& name, const QVector<ShareFile>& files, qint64 total) {
        CHECK(name == QStringLiteral("Emisor"));
        CHECK(files.size() == 3);
        CHECK(total == 5 + big.size());
        accepted = true;
        session->accept(pair.received);
    });
    REQUIRE(waitFor([&]() { return done; }, 20000));
    INFO(message.toStdString());
    CHECK(ok);
    CHECK(codeAsked);
    CHECK(accepted);
    CHECK(readAll(pair.received + QStringLiteral("/one.txt")) == "hello");
    CHECK(readAll(pair.received + QStringLiteral("/tree/big.bin")) == big);
    CHECK(QFileInfo(pair.received + QStringLiteral("/tree/deep/empty.dat")).size() == 0);
    CHECK(pair.sender.findPeer(pair.receiver.deviceId()));
    CHECK(pair.receiver.findPeer(pair.sender.deviceId()));

    // ---- second transfer: trusted, no code, same names get "(2)" instead of overwriting
    pair.sessions.clear();
    ShareSender s2(&pair.sender);
    bool done2 = false, ok2 = false, asked2 = false;
    QObject::connect(&s2, &ShareSender::codeRequested, [&](const QString&) { asked2 = true; });
    QObject::connect(&s2, &ShareSender::finished, [&](bool o, const QString&) { done2 = true; ok2 = o; });
    s2.start(QHostAddress::LocalHost, pair.server.port(), pair.receiver.deviceId(), QStringLiteral("Receptor"),
             { src.filePath(QStringLiteral("one.txt")) });
    REQUIRE(waitFor([&]() { return !pair.sessions.isEmpty(); }));
    ReceiverSession* session2 = pair.sessions.first();
    QObject::connect(session2, &ReceiverSession::offerReceived,
                     [&](const QString&, const QVector<ShareFile>&, qint64) { session2->accept(pair.received); });
    REQUIRE(waitFor([&]() { return done2; }));
    CHECK(ok2);
    CHECK_FALSE(asked2);
    CHECK(readAll(pair.received + QStringLiteral("/one.txt")) == "hello");
    CHECK(readAll(pair.received + QStringLiteral("/one (2).txt")) == "hello");
}

TEST_CASE("a wrong pairing code pairs nothing and receives nothing", "[share]") {
    TestApp app;
    Pair pair;
    QTemporaryDir src;
    writeFile(src.filePath(QStringLiteral("a.txt")), "data");

    ShareSender sender(&pair.sender);
    bool done = false, ok = true;
    QObject::connect(&sender, &ShareSender::codeRequested, [&](const QString&) { sender.provideCode(QStringLiteral("AAAA-AAAA")); });
    QObject::connect(&sender, &ShareSender::finished, [&](bool o, const QString&) { done = true; ok = o; });
    bool offered = false;
    QObject::connect(&pair.server, &ShareReceiver::incomingSession, [&](ReceiverSession* s) {
        QObject::connect(s, &ReceiverSession::offerReceived, [&](const QString&, const QVector<ShareFile>&, qint64) { offered = true; });
    });
    sender.start(QHostAddress::LocalHost, pair.server.port(), pair.receiver.deviceId(), QStringLiteral("Receptor"),
                 { src.filePath(QStringLiteral("a.txt")) });
    REQUIRE(waitFor([&]() { return done; }));
    CHECK_FALSE(ok);
    CHECK_FALSE(offered);
    CHECK_FALSE(pair.receiver.findPeer(pair.sender.deviceId()));
    CHECK_FALSE(pair.sender.findPeer(pair.receiver.deviceId()));
    CHECK_FALSE(QFileInfo::exists(pair.received));
}

TEST_CASE("the receiver can refuse, and a forgotten pairing is reported", "[share]") {
    TestApp app;
    Pair pair;
    QTemporaryDir src;
    writeFile(src.filePath(QStringLiteral("a.txt")), "data");

    // Pair first.
    {
        ShareSender s(&pair.sender);
        bool done = false;
        QObject::connect(&s, &ShareSender::codeRequested, [&](const QString&) { s.provideCode(pair.code); });
        QObject::connect(&s, &ShareSender::finished, [&](bool, const QString&) { done = true; });
        s.start(QHostAddress::LocalHost, pair.server.port(), pair.receiver.deviceId(), QStringLiteral("R"),
                { src.filePath(QStringLiteral("a.txt")) });
        REQUIRE(waitFor([&]() { return !pair.sessions.isEmpty(); }));
        QObject::connect(pair.sessions.first(), &ReceiverSession::offerReceived,
                         [&](const QString&, const QVector<ShareFile>&, qint64) { pair.sessions.first()->reject(); });
        REQUIRE(waitFor([&]() { return done; }));
    }
    CHECK(pair.receiver.findPeer(pair.sender.deviceId()));
    CHECK_FALSE(QFileInfo::exists(pair.received + QStringLiteral("/a.txt")));

    // The receiver forgets the sender: the sender is told and drops its side too.
    pair.receiver.removePeer(pair.sender.deviceId());
    ShareSender s2(&pair.sender);
    bool done2 = false, ok2 = true;
    QObject::connect(&s2, &ShareSender::finished, [&](bool o, const QString&) { done2 = true; ok2 = o; });
    s2.start(QHostAddress::LocalHost, pair.server.port(), pair.receiver.deviceId(), QStringLiteral("R"),
             { src.filePath(QStringLiteral("a.txt")) });
    REQUIRE(waitFor([&]() { return done2; }));
    CHECK_FALSE(ok2);
    CHECK_FALSE(pair.sender.findPeer(pair.receiver.deviceId()));
}

TEST_CASE("a sender that announces an unsafe path is stopped before anything is written", "[share]") {
    TestApp app;
    QTemporaryDir dir;
    ShareStore receiver(dir.filePath(QStringLiteral("r.ini")));
    ShareStore sender(dir.filePath(QStringLiteral("s.ini")));
    // A pairing so the malicious offer can be sent over a valid, authenticated channel.
    const QByteArray secret = randomBytes(32);
    receiver.addOrUpdatePeer({ sender.deviceId(), QStringLiteral("Emisor"), secret });
    ShareReceiver server(&receiver);
    REQUIRE(server.start());
    bool finished = false;
    bool ok = true;
    QObject::connect(&server, &ShareReceiver::incomingSession, [&](ReceiverSession* s) {
        QObject::connect(s, &ReceiverSession::finished, [&](bool o, const QString&, const QStringList&) { finished = true; ok = o; });
    });

    auto* socket = new QTcpSocket;
    socket->connectToHost(QHostAddress::LocalHost, server.port());
    SecureChannel channel(socket);
    const QByteArray nc = randomBytes(16);
    QByteArray ns;
    bool gotReply = false;
    QObject::connect(&channel, &SecureChannel::frame, [&](FrameType type, const QByteArray& payload) {
        if (type == FrameType::HelloReply) {
            ns = QByteArray::fromHex(QJsonDocument::fromJson(payload).object().value(QStringLiteral("nonce")).toString().toLatin1());
            gotReply = true;
        }
    });
    REQUIRE(waitFor([&]() { return socket->state() == QAbstractSocket::ConnectedState; }));
    channel.send(FrameType::Hello,
                 QJsonDocument(QJsonObject{ { QStringLiteral("mode"), QStringLiteral("auth") },
                                            { QStringLiteral("id"), sender.deviceId() },
                                            { QStringLiteral("name"), QStringLiteral("Emisor") },
                                            { QStringLiteral("nonce"), QString::fromLatin1(nc.toHex()) } })
                     .toJson(QJsonDocument::Compact));
    REQUIRE(waitFor([&]() { return gotReply; }));
    channel.setKey(sessionKey(secret, nc, ns, sender.deviceId(), receiver.deviceId()));
    channel.send(FrameType::Proof);
    channel.send(FrameType::Offer, "{\"files\":[{\"p\":\"../../evil.txt\",\"s\":4}]}");
    REQUIRE(waitFor([&]() { return finished; }));
    CHECK_FALSE(ok);
}

TEST_CASE("discovery lists a device that announces itself and ignores the rest", "[share]") {
    TestApp app;
    QTemporaryDir dir;
    ShareStore a(dir.filePath(QStringLiteral("a.ini")));
    ShareStore b(dir.filePath(QStringLiteral("b.ini")));
    a.setDeviceName(QStringLiteral("Equipo A"));

    constexpr quint16 portA = 47193, portB = 47194;
    ShareDiscovery announcer(&a);
    ShareDiscovery listener(&b);
    REQUIRE(announcer.start(51234, portA));
    REQUIRE(listener.start(0, portB));
    announcer.addExtraTarget(QHostAddress::LocalHost, portB);
    announcer.announceNow();

    REQUIRE(waitFor([&]() { return !listener.peers().isEmpty(); }));
    const DiscoveredPeer peer = listener.peers().first();
    CHECK(peer.id == a.deviceId());
    CHECK(peer.name == QStringLiteral("Equipo A"));
    CHECK(peer.port == 51234);
    CHECK_FALSE(peer.paired);
    // A device never lists itself.
    CHECK(announcer.peers().isEmpty());
}
