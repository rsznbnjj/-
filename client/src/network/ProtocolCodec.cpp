#include "ProtocolCodec.h"
#include <cstring>

#ifdef _WIN32
#include <winsock2.h>
#include <windows.h>
#else
#include <arpa/inet.h>
#endif

std::vector<uint8_t> ProtocolCodec::encode(uint16_t cmdId, uint32_t seqNum,
                                            const std::vector<uint8_t>& body) {
    PacketHeader header;
    header.magic   = htons(PACKET_MAGIC);
    header.version = PROTO_VERSION;
    header.length  = htonl(static_cast<uint32_t>(body.size()));
    header.cmdId   = htons(cmdId);
    header.seqNum  = htonl(seqNum);

    std::vector<uint8_t> packet(HEADER_SIZE + body.size());
    std::memcpy(packet.data(), &header, HEADER_SIZE);
    if (!body.empty()) {
        std::memcpy(packet.data() + HEADER_SIZE, body.data(), body.size());
    }
    return packet;
}

bool ProtocolCodec::decodeHeader(const uint8_t* data, size_t len,
                                  PacketHeader& header) {
    if (len < HEADER_SIZE) return false;
    std::memcpy(&header, data, HEADER_SIZE);
    header.magic  = ntohs(header.magic);
    header.length = ntohl(header.length);
    header.cmdId  = ntohs(header.cmdId);
    header.seqNum = ntohl(header.seqNum);
    return true;
}

bool ProtocolCodec::validateHeader(const PacketHeader& header) {
    return header.magic == PACKET_MAGIC &&
           header.version == PROTO_VERSION &&
           header.length <= 1048576;
}
