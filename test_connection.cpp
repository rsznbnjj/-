// Minimal test: connect to gomoku server and verify handshake protocol
// Compile: cl /EHsc /Fe:test_connection.exe test_connection.cpp /link ws2_32.lib
#include <winsock2.h>
#include <ws2tcpip.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <vector>

#pragma comment(lib, "ws2_32.lib")

// Protocol constants (from proto/gomoku_defs.h)
static const uint8_t MAGIC_HIGH = 0xAB;
static const uint8_t MAGIC_LOW  = 0xCD;
static const uint8_t VERSION    = 0x01;
static const size_t HEADER_SIZE = 13;

// Encode a raw packet (no crypto)
std::vector<uint8_t> encodePacket(uint16_t cmdId, uint32_t seqNum,
                                   const std::vector<uint8_t>& body) {
    std::vector<uint8_t> pkt(HEADER_SIZE + body.size());
    pkt[0] = MAGIC_HIGH;
    pkt[1] = MAGIC_LOW;
    pkt[2] = VERSION;
    uint32_t len = static_cast<uint32_t>(body.size());
    pkt[3] = static_cast<uint8_t>((len >> 24) & 0xFF);
    pkt[4] = static_cast<uint8_t>((len >> 16) & 0xFF);
    pkt[5] = static_cast<uint8_t>((len >> 8) & 0xFF);
    pkt[6] = static_cast<uint8_t>(len & 0xFF);
    pkt[7] = static_cast<uint8_t>((cmdId >> 8) & 0xFF);
    pkt[8] = static_cast<uint8_t>(cmdId & 0xFF);
    pkt[9] = static_cast<uint8_t>((seqNum >> 24) & 0xFF);
    pkt[10] = static_cast<uint8_t>((seqNum >> 16) & 0xFF);
    pkt[11] = static_cast<uint8_t>((seqNum >> 8) & 0xFF);
    pkt[12] = static_cast<uint8_t>(seqNum & 0xFF);
    if (!body.empty())
        memcpy(pkt.data() + HEADER_SIZE, body.data(), body.size());
    return pkt;
}

bool decodeHeader(const uint8_t* data, size_t size,
                  uint16_t& cmdId, uint32_t& seqNum, uint32_t& bodyLen) {
    if (size < HEADER_SIZE) return false;
    if (data[0] != MAGIC_HIGH || data[1] != MAGIC_LOW) return false;
    if (data[2] != VERSION) return false;
    bodyLen = (static_cast<uint32_t>(data[3]) << 24) |
              (static_cast<uint32_t>(data[4]) << 16) |
              (static_cast<uint32_t>(data[5]) << 8)  |
              static_cast<uint32_t>(data[6]);
    cmdId = (static_cast<uint16_t>(data[7]) << 8) | static_cast<uint16_t>(data[8]);
    seqNum = (static_cast<uint32_t>(data[9])  << 24) |
             (static_cast<uint32_t>(data[10]) << 16) |
             (static_cast<uint32_t>(data[11]) << 8)  |
             static_cast<uint32_t>(data[12]);
    return true;
}

void printHex(const uint8_t* data, size_t len) {
    for (size_t i = 0; i < len; i++)
        printf("%02X ", data[i]);
    printf("\n");
}

int main() {
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        printf("WSAStartup failed\n");
        return 1;
    }

    SOCKET sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock == INVALID_SOCKET) {
        printf("socket() failed: %d\n", WSAGetLastError());
        WSACleanup();
        return 1;
    }

    struct sockaddr_in addr;
    addr.sin_family = AF_INET;
    addr.sin_port = htons(9527);
    inet_pton(AF_INET, "192.168.84.129", &addr.sin_addr);

    printf("Connecting to 192.168.84.129:9527...\n");
    if (connect(sock, (struct sockaddr*)&addr, sizeof(addr)) != 0) {
        printf("connect() failed: %d\n", WSAGetLastError());
        closesocket(sock);
        WSACleanup();
        return 1;
    }
    printf("TCP connected!\n");

    // Set 5-second timeout
    int timeout = 5000;
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, (const char*)&timeout, sizeof(timeout));

    // Build a minimal ClientHello (CMD 9001) with valid structure:
    // uint16 keyLen (NBO) + uint8[keyLen] ECDH key + uint8[16] nonce
    uint16_t keyLen = 65; // uncompressed P-256
    std::vector<uint8_t> clientHello;
    clientHello.push_back(static_cast<uint8_t>(keyLen >> 8));
    clientHello.push_back(static_cast<uint8_t>(keyLen & 0xFF));
    // Fill with placeholder ECDH key bytes
    for (int i = 0; i < keyLen; i++)
        clientHello.push_back(static_cast<uint8_t>(i));
    // Fill with placeholder nonce bytes
    for (int i = 0; i < 16; i++)
        clientHello.push_back(static_cast<uint8_t>(0xAA + i));

    auto pkt = encodePacket(9001, 1, clientHello);
    printf("Sending ClientHello (CMD=9001): %zu bytes\n", pkt.size());
    int sent = send(sock, (const char*)pkt.data(), (int)pkt.size(), 0);
    printf("Sent %d bytes\n", sent);

    // Read response
    uint8_t buf[4096];
    int recvd = recv(sock, (char*)buf, sizeof(buf), 0);
    if (recvd <= 0) {
        printf("recv() failed or closed: %d (WSAError: %d)\n", recvd, WSAGetLastError());
    } else {
        printf("Received %d bytes\n", recvd);
        printHex(buf, recvd > 64 ? 64 : recvd);

        // Try to decode header
        uint16_t rspCmdId;
        uint32_t rspSeqNum, rspBodyLen;
        if (decodeHeader(buf, recvd, rspCmdId, rspSeqNum, rspBodyLen)) {
            printf("Valid packet: cmdId=%u seqNum=%u bodyLen=%u\n",
                   rspCmdId, rspSeqNum, rspBodyLen);
            if (rspCmdId == 9002) {
                printf("Got ServerHello! Handshake protocol is working.\n");
            } else if (rspCmdId == 0) {
                printf("Got heartbeat response (cmdId=0)\n");
            } else {
                printf("Unexpected cmdId\n");
            }
        } else {
            printf("Invalid or partial header\n");
        }
    }

    closesocket(sock);
    WSACleanup();
    printf("Done.\n");
    return 0;
}
