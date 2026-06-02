#ifndef GOMOKU_CLIENT_PROTOCOL_CODEC_H
#define GOMOKU_CLIENT_PROTOCOL_CODEC_H

#include <cstdint>
#include <vector>

#pragma pack(push, 1)
struct PacketHeader {
    uint16_t magic;
    uint8_t  version;
    uint32_t length;
    uint16_t cmdId;
    uint32_t seqNum;
};
#pragma pack(pop)

static constexpr uint16_t PACKET_MAGIC   = 0xABCD;
static constexpr uint8_t  PROTO_VERSION  = 0x01;
static constexpr size_t   HEADER_SIZE    = sizeof(PacketHeader);

class ProtocolCodec {
public:
    static std::vector<uint8_t> encode(uint16_t cmdId, uint32_t seqNum,
                                       const std::vector<uint8_t>& body);

    static bool decodeHeader(const uint8_t* data, size_t len,
                             PacketHeader& header);

    static bool validateHeader(const PacketHeader& header);
};

#endif
