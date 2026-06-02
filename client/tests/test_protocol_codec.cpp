#include <QtTest>
#include "network/ProtocolCodec.h"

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

QTEST_MAIN(TestProtocolCodec)
#include "test_protocol_codec.moc"
