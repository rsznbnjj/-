#include <QtTest>
#include <QTcpServer>
#include <QTcpSocket>
#include <QSignalSpy>
#include "network/ProtocolCodec.h"
#include "network/NetworkManager.h"

// ===================== ProtocolCodec Tests =====================

class TestProtocolCodec : public QObject {
    Q_OBJECT

private slots:
    void testEncodeDecodeRoundtrip() {
        std::vector<uint8_t> body = {0x01, 0x02, 0x03, 0x04};
        auto packet = ProtocolCodec::encode(0x1234, 42, body);

        QCOMPARE(packet.size(), HEADER_SIZE + 4);

        PacketHeader header;
        QVERIFY(ProtocolCodec::decodeHeader(packet.data(), packet.size(), header));
        QCOMPARE(header.magic, PACKET_MAGIC);
        QCOMPARE(header.version, PROTO_VERSION);
        QCOMPARE(header.length, 4u);
        QCOMPARE(header.cmdId, 0x1234);
        QCOMPARE(header.seqNum, 42u);

        QCOMPARE(packet[HEADER_SIZE], 0x01);
        QCOMPARE(packet[HEADER_SIZE + 1], 0x02);
        QCOMPARE(packet[HEADER_SIZE + 2], 0x03);
        QCOMPARE(packet[HEADER_SIZE + 3], 0x04);
    }

    void testEncodeEmptyBody() {
        auto packet = ProtocolCodec::encode(0x0001, 1, std::vector<uint8_t>());
        QCOMPARE(packet.size(), HEADER_SIZE);

        PacketHeader header;
        QVERIFY(ProtocolCodec::decodeHeader(packet.data(), packet.size(), header));
        QCOMPARE(header.length, 0u);
    }

    void testDecodePartialHeader() {
        uint8_t data[10] = {0};
        PacketHeader header;
        QVERIFY(!ProtocolCodec::decodeHeader(data, 10, header));
        QVERIFY(!ProtocolCodec::decodeHeader(data, 12, header));
    }

    void testRejectBadMagic() {
        auto packet = ProtocolCodec::encode(0x0001, 1, std::vector<uint8_t>{0xFF});
        packet[1] = 0x00;

        PacketHeader header;
        QVERIFY(ProtocolCodec::decodeHeader(packet.data(), packet.size(), header));
        QVERIFY(!ProtocolCodec::validateHeader(header));
    }

    void testRejectBadVersion() {
        auto packet = ProtocolCodec::encode(0x0001, 1, std::vector<uint8_t>());
        packet[2] = 0xFF;

        PacketHeader header;
        QVERIFY(ProtocolCodec::decodeHeader(packet.data(), packet.size(), header));
        QVERIFY(!ProtocolCodec::validateHeader(header));
    }

    void testRejectOversizedLength() {
        PacketHeader h;
        h.magic = PACKET_MAGIC;
        h.version = PROTO_VERSION;
        h.length = 1048577;
        h.cmdId = 0;
        h.seqNum = 0;

        QVERIFY(!ProtocolCodec::validateHeader(h));
    }

    void testAcceptMaxLength() {
        PacketHeader h;
        h.magic = PACKET_MAGIC;
        h.version = PROTO_VERSION;
        h.length = 1048576;
        h.cmdId = 0;
        h.seqNum = 0;

        QVERIFY(ProtocolCodec::validateHeader(h));
    }
};

// ===================== NetworkManager Tests =====================

class TestNetworkManager : public QObject {
    Q_OBJECT

private:
    QTcpServer* testServer_;

private slots:
    void initTestCase() {
        testServer_ = new QTcpServer(this);
        QVERIFY(testServer_->listen(QHostAddress::LocalHost, 0));
    }

    void cleanupTestCase() {
        testServer_->close();
    }

    void testConnectAndDisconnect() {
        NetworkManager manager;
        QSignalSpy connectedSpy(&manager, &NetworkManager::connected);
        QSignalSpy disconnectedSpy(&manager, &NetworkManager::disconnected);

        manager.connectToServer("127.0.0.1", testServer_->serverPort());
        QVERIFY(testServer_->waitForNewConnection(3000));
        QVERIFY(connectedSpy.wait(3000));

        QCOMPARE(manager.state(), NetworkManager::State::Handshaking);

        manager.disconnect();
        QVERIFY(disconnectedSpy.wait(3000));
        QCOMPARE(manager.state(), NetworkManager::State::Disconnected);
    }

    void testSendAndReceivePacket() {
        NetworkManager client;
        QSignalSpy connectedSpy(&client, &NetworkManager::connected);
        QSignalSpy packetSpy(&client, &NetworkManager::packetReceived);

        client.connectToServer("127.0.0.1", testServer_->serverPort());
        QVERIFY(testServer_->waitForNewConnection(3000));
        QVERIFY(connectedSpy.wait(3000));

        // Manually send a valid packet from server
        QTcpSocket* serverSock = testServer_->nextPendingConnection();
        QVERIFY(serverSock != nullptr);

        std::vector<uint8_t> body = {0xAA, 0xBB};
        auto packet = ProtocolCodec::encode(0x1001, 1, body);
        serverSock->write(reinterpret_cast<const char*>(packet.data()),
                          static_cast<qint64>(packet.size()));
        QVERIFY(serverSock->waitForBytesWritten(3000));

        QVERIFY(packetSpy.wait(3000));
        QCOMPARE(packetSpy.count(), 1);

        QList<QVariant> args = packetSpy.takeFirst();
        uint16_t cmdId = args[0].value<uint16_t>();
        QByteArray bodyData = args[1].value<QByteArray>();

        QCOMPARE(cmdId, 0x1001);

        // After receiving first packet, state should be Connected
        QCOMPARE(client.state(), NetworkManager::State::Connected);

        serverSock->close();
        client.disconnect();
    }

    void testSeqNumTracking() {
        NetworkManager client;
        QSignalSpy connectedSpy(&client, &NetworkManager::connected);

        client.connectToServer("127.0.0.1", testServer_->serverPort());
        QVERIFY(testServer_->waitForNewConnection(3000));
        QVERIFY(connectedSpy.wait(3000));

        QVERIFY(client.nextSendSeqNum() >= 1);

        client.sendPacket(0x0001, std::vector<uint8_t>());
        client.sendPacket(0x0002, std::vector<uint8_t>());
        QVERIFY(client.nextSendSeqNum() >= 3);

        client.disconnect();
    }

    void testSeqNumInvalidOrder() {
        NetworkManager client;
        QSignalSpy connectedSpy(&client, &NetworkManager::connected);
        QSignalSpy errorSpy(&client, &NetworkManager::errorOccurred);

        client.connectToServer("127.0.0.1", testServer_->serverPort());
        QVERIFY(testServer_->waitForNewConnection(3000));
        QVERIFY(connectedSpy.wait(3000));

        QTcpSocket* serverSock = testServer_->nextPendingConnection();
        QVERIFY(serverSock != nullptr);

        // Send packet with seqNum 5 (jump ahead)
        auto packet = ProtocolCodec::encode(0x0001, 5, std::vector<uint8_t>());
        serverSock->write(reinterpret_cast<const char*>(packet.data()),
                          static_cast<qint64>(packet.size()));
        QVERIFY(serverSock->waitForBytesWritten(3000));

        // Wait for error - duplicate or out-of-order should trigger disconnect
        QVERIFY(errorSpy.wait(3000));

        serverSock->close();
    }
};

QTEST_MAIN(TestProtocolCodec)
// QTEST_MAIN(TestNetworkManager)
// Can't use two QTEST_MAIN in same file; use separate executables
