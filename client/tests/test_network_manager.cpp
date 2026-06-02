#include <QtTest>
#include <QTcpServer>
#include <QTcpSocket>
#include <QSignalSpy>
#include "network/NetworkManager.h"
#include "network/ProtocolCodec.h"

class TestNetworkManager : public QObject {
    Q_OBJECT

private:
    QTcpServer* testServer_;

    // Helper: accept a pending connection and return the server-side socket
    QTcpSocket* acceptConnection(NetworkManager& client, int timeout = 5000) {
        QSignalSpy connectedSpy(&client, &NetworkManager::connected);
        client.connectToServer("127.0.0.1", testServer_->serverPort());
        if (!testServer_->waitForNewConnection(timeout)) return nullptr;
        if (!connectedSpy.wait(timeout)) return nullptr;
        QTcpSocket* s = testServer_->nextPendingConnection();
        return s;
    }

private slots:
    void initTestCase() {
        testServer_ = new QTcpServer(this);
        QVERIFY(testServer_->listen(QHostAddress::LocalHost, 0));
    }

    void cleanupTestCase() {
        testServer_->close();
    }

    void cleanup() {
        // Drain any leftover pending connections
        while (testServer_->hasPendingConnections()) {
            QTcpSocket* s = testServer_->nextPendingConnection();
            s->close();
            s->deleteLater();
        }
    }

    void testConnectAndDisconnect() {
        NetworkManager manager;
        QTcpSocket* serverSock = acceptConnection(manager);
        QVERIFY(serverSock != nullptr);
        QCOMPARE(manager.state(), NetworkManager::State::Handshaking);

        // Close server side first so client detects disconnect
        serverSock->close();

        QSignalSpy disconnectedSpy(&manager, &NetworkManager::disconnected);
        QVERIFY(disconnectedSpy.wait(5000));
        QCOMPARE(manager.state(), NetworkManager::State::Disconnected);

        serverSock->deleteLater();
    }

    void testSendAndReceivePacket() {
        NetworkManager client;
        QSignalSpy packetSpy(&client, &NetworkManager::packetReceived);

        QTcpSocket* serverSock = acceptConnection(client);
        QVERIFY(serverSock != nullptr);

        // Send a valid packet from server to client
        std::vector<uint8_t> body = {0xAA, 0xBB};
        auto packet = ProtocolCodec::encode(0x1001, 1, body);
        serverSock->write(reinterpret_cast<const char*>(packet.data()),
                          static_cast<qint64>(packet.size()));

        QVERIFY(packetSpy.wait(5000));
        QCOMPARE(packetSpy.count(), 1);

        QList<QVariant> args = packetSpy.takeFirst();
        quint16 cmdId = args[0].value<quint16>();
        QByteArray bodyData = args[1].toByteArray();

        QCOMPARE(cmdId, 0x1001);
        QCOMPARE(bodyData.size(), 2);
        QCOMPARE(static_cast<uint8_t>(bodyData[0]), 0xAA);
        QCOMPARE(static_cast<uint8_t>(bodyData[1]), 0xBB);

        // After receiving first packet, state should be Connected
        QCOMPARE(client.state(), NetworkManager::State::Connected);

        serverSock->close();
        serverSock->deleteLater();
        client.disconnect();
    }

    void testSendClientPacket() {
        NetworkManager client;
        QTcpSocket* serverSock = acceptConnection(client);
        QVERIFY(serverSock != nullptr);

        uint32_t seqBefore = client.nextSendSeqNum();

        std::vector<uint8_t> body = {0x01};
        client.sendPacket(0x0020, body);

        QCOMPARE(client.nextSendSeqNum(), seqBefore + 1);

        // Wait for readyRead on server socket
        QSignalSpy readySpy(serverSock, &QTcpSocket::readyRead);
        QVERIFY(readySpy.wait(5000));

        QByteArray received = serverSock->readAll();
        QVERIFY(received.size() > 0);

        PacketHeader header;
        QVERIFY(ProtocolCodec::decodeHeader(
            reinterpret_cast<const uint8_t*>(received.constData()),
            static_cast<size_t>(received.size()), header));
        QCOMPARE(header.cmdId, 0x0020);

        serverSock->close();
        serverSock->deleteLater();
        client.disconnect();
    }

    void testSeqNumInvalidOrder() {
        NetworkManager client;
        QSignalSpy errorSpy(&client, &NetworkManager::errorOccurred);

        QTcpSocket* serverSock = acceptConnection(client);
        QVERIFY(serverSock != nullptr);

        // Send packet with seqNum 0 (not > maxAcceptedSeqNum which is 0)
        auto packet = ProtocolCodec::encode(0x0001, 0, std::vector<uint8_t>());
        serverSock->write(reinterpret_cast<const char*>(packet.data()),
                          static_cast<qint64>(packet.size()));

        QVERIFY(errorSpy.wait(5000));

        serverSock->close();
        serverSock->deleteLater();
        client.disconnect();
    }

    void testMultiplePackets() {
        NetworkManager client;
        QSignalSpy packetSpy(&client, &NetworkManager::packetReceived);

        QTcpSocket* serverSock = acceptConnection(client);
        QVERIFY(serverSock != nullptr);

        // Send two packets
        auto pkt1 = ProtocolCodec::encode(0x0001, 1, std::vector<uint8_t>{0x10});
        auto pkt2 = ProtocolCodec::encode(0x0002, 2, std::vector<uint8_t>{0x20});

        QByteArray combined;
        combined.append(reinterpret_cast<const char*>(pkt1.data()),
                        static_cast<int>(pkt1.size()));
        combined.append(reinterpret_cast<const char*>(pkt2.data()),
                        static_cast<int>(pkt2.size()));

        serverSock->write(combined);

        QVERIFY(packetSpy.wait(5000));
        QCOMPARE(packetSpy.count(), 2);

        serverSock->close();
        serverSock->deleteLater();
        client.disconnect();
    }
};

QTEST_MAIN(TestNetworkManager)
#include "test_network_manager.moc"
