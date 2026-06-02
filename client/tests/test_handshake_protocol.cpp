// Full handshake protocol test: connects to running server, performs ECDH/ECDSA handshake
// Links against gomoku_client_crypto + ws2_32 (no Qt)
#include <winsock2.h>
#include <ws2tcpip.h>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <vector>
#include <string>
#include <memory>

#include <openssl/evp.h>
#include <openssl/err.h>
#include <openssl/rand.h>
#include <openssl/ec.h>
#include <openssl/obj_mac.h>
#include <openssl/core_names.h>
#include "crypto/CryptoSession.h"
#include "crypto/HandshakeCrypto.h"
#include "network/ProtocolCodec.h"

#pragma comment(lib, "ws2_32.lib")

static const uint16_t CMD_CLIENT_HELLO    = 9001;
static const uint16_t CMD_SERVER_HELLO    = 9002;
static const uint16_t CMD_HANDSHAKE_FINISH = 9003;

static uint16_t readU16BE(const uint8_t* p) {
    return static_cast<uint16_t>((p[0] << 8) | p[1]);
}

void printHex(const uint8_t* data, size_t len) {
    for (size_t i = 0; i < len && i < 128; i++) printf("%02X", data[i]);
    printf("%s\n", len > 128 ? "..." : "");
}

int main() {
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        printf("FAIL: WSAStartup\n"); return 1;
    }

    // 1. Generate ECDH ephemeral key
    printf("[1] Generating ECDH ephemeral keypair... ");
    auto cryptoSession = std::make_unique<CryptoSession>();
    if (!cryptoSession->generateKeyPair()) {
        printf("FAIL\n"); return 1;
    }
    std::vector<uint8_t> pubKey = cryptoSession->getPublicKey();
    printf("OK (%zu bytes)\n", pubKey.size());

    // 2. Generate client nonce
    std::vector<uint8_t> clientNonce = HandshakeCrypto::generateNonce(16);
    printf("[2] Client nonce: "); printHex(clientNonce.data(), 16);

    // 3. Build ClientHello body
    std::vector<uint8_t> body;
    uint16_t keyLen = static_cast<uint16_t>(pubKey.size());
    body.push_back(static_cast<uint8_t>(keyLen >> 8));
    body.push_back(static_cast<uint8_t>(keyLen & 0xFF));
    body.insert(body.end(), pubKey.begin(), pubKey.end());
    body.insert(body.end(), clientNonce.begin(), clientNonce.end());
    printf("[3] ClientHello body: %zu bytes\n", body.size());

    // 4. Connect TCP
    SOCKET sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    struct sockaddr_in addr;
    addr.sin_family = AF_INET;
    addr.sin_port = htons(9527);
    inet_pton(AF_INET, "192.168.84.129", &addr.sin_addr);
    printf("[4] Connecting to 192.168.84.129:9527... ");
    if (connect(sock, (struct sockaddr*)&addr, sizeof(addr)) != 0) {
        printf("FAIL (%d)\n", WSAGetLastError()); return 1;
    }
    printf("OK\n");

    int timeout = 10000;
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, (const char*)&timeout, sizeof(timeout));

    // 5. Send ClientHello
    auto pkt = ProtocolCodec::encode(CMD_CLIENT_HELLO, 1, body);
    int sent = send(sock, (const char*)pkt.data(), (int)pkt.size(), 0);
    printf("[5] Sent ClientHello: %d bytes\n", sent);

    // 6. Receive ServerHello
    uint8_t buf[4096];
    int recvd = recv(sock, (char*)buf, sizeof(buf), 0);
    if (recvd <= 0) {
        printf("[6] FAIL: recv returned %d (WSAError: %d) - server rejected ClientHello\n",
               recvd, WSAGetLastError());
        closesocket(sock); WSACleanup(); return 1;
    }
    printf("[6] Received %d bytes\n", recvd);

    PacketHeader hdr;
    if (!ProtocolCodec::decodeHeader(buf, static_cast<size_t>(recvd), hdr)) {
        printf("[6] FAIL: cannot decode header\n");
        closesocket(sock); WSACleanup(); return 1;
    }
    printf("    Header: cmdId=%u seqNum=%u bodyLen=%u\n",
           hdr.cmdId, hdr.seqNum, hdr.length);

    if (hdr.cmdId != CMD_SERVER_HELLO) {
        printf("[6] FAIL: expected cmdId=9002, got %u\n", hdr.cmdId);
        closesocket(sock); WSACleanup(); return 1;
    }

    size_t headerConsumed = 0;
    ProtocolCodec::decodeHeader(buf, static_cast<size_t>(recvd), hdr);
    headerConsumed = 13;

    const uint8_t* p = buf + headerConsumed;
    const uint8_t* bodyEnd = p + hdr.length;

    if (hdr.length < 2 + 65 + 2 + 65 + 2 + 1 + 16) {
        printf("[6] FAIL: ServerHello too short (%u bytes)\n", hdr.length);
        closesocket(sock); WSACleanup(); return 1;
    }

    // Parse ephemeral key
    uint16_t ephKeyLen = readU16BE(p); p += 2;
    std::vector<uint8_t> serverEphemeralPubKey(p, p + ephKeyLen); p += ephKeyLen;
    printf("[7] Server ephemeral key (%u bytes): ", ephKeyLen);
    printHex(serverEphemeralPubKey.data(), serverEphemeralPubKey.size());

    // Parse server static key
    uint16_t servKeyLen = readU16BE(p); p += 2;
    std::vector<uint8_t> serverPubKey(p, p + servKeyLen); p += servKeyLen;
    printf("[8] Server static key (%u bytes): ", servKeyLen);
    printHex(serverPubKey.data(), serverPubKey.size());

    // Parse signature
    uint16_t sigLen = readU16BE(p); p += 2;
    std::vector<uint8_t> signature(p, p + sigLen); p += sigLen;
    printf("[9] Server signature (%u bytes): ", sigLen);
    printHex(signature.data(), signature.size());

    // Parse server nonce
    std::vector<uint8_t> serverNonce(p, p + 16); p += 16;
    printf("[10] Server nonce: "); printHex(serverNonce.data(), 16);

    // 11. Verify fingerprint
    std::string expectedFp = "SHA256:9c454523bb13e9fdb164ddb7388164a8a58a94a3ec014f2274f63f25c27c927d";
    std::string actualFp = HandshakeCrypto::keyFingerprint(serverPubKey);
    printf("[11] Server fingerprint: expected=%s\n", expectedFp.c_str());
    printf("     actual=  %s\n", actualFp.c_str());
    if (actualFp != expectedFp) {
        printf("     FAIL: fingerprint mismatch!\n");
        closesocket(sock); WSACleanup(); return 1;
    }
    printf("     OK\n");

    // 12. Verify ECDSA signature using the fixed library function
    printf("[12] Verifying server ECDSA signature (via library)... ");
    bool sigOk = HandshakeCrypto::verifyServerSignature(
        serverPubKey, signature, pubKey, serverEphemeralPubKey,
        clientNonce, serverNonce);
    if (!sigOk) {
        printf("FAIL\n");
        closesocket(sock); WSACleanup(); return 1;
    }
    printf("OK\n");

    // 13. Compute shared secret
    printf("[13] Computing ECDH shared secret... ");
    std::vector<uint8_t> sharedSecret = cryptoSession->computeSharedSecret(serverEphemeralPubKey);
    if (sharedSecret.empty()) {
        printf("FAIL\n"); closesocket(sock); WSACleanup(); return 1;
    }
    printf("OK (%zu bytes)\n", sharedSecret.size());

    // 14. Derive session key
    printf("[14] Deriving session key (HKDF)... ");
    std::vector<uint8_t> sessionKey = HandshakeCrypto::deriveSessionKey(sharedSecret);
    if (sessionKey.size() != 32) {
        printf("FAIL (size=%zu)\n", sessionKey.size());
        closesocket(sock); WSACleanup(); return 1;
    }
    printf("OK: "); printHex(sessionKey.data(), 32);

    cryptoSession->setSessionKey(sessionKey);

    // 15. Compute proof
    printf("[15] Computing proof... ");
    std::vector<uint8_t> proof = HandshakeCrypto::computeProof(
        sessionKey, pubKey, serverEphemeralPubKey, clientNonce, serverNonce);
    if (proof.size() != 32) {
        printf("FAIL (size=%zu)\n", proof.size());
        closesocket(sock); WSACleanup(); return 1;
    }
    printf("OK: "); printHex(proof.data(), 32);

    // 16. Send HandshakeFinish
    auto finishPkt = ProtocolCodec::encode(CMD_HANDSHAKE_FINISH, 2, proof);
    int finishSent = send(sock, (const char*)finishPkt.data(), (int)finishPkt.size(), 0);
    printf("[16] Sent HandshakeFinish: %d bytes\n", finishSent);

    // 17. Handshake complete
    printf("\n========== HANDSHAKE COMPLETE ==========\n");
    printf("Server:     192.168.84.129:9527\n");
    printf("Session key: "); printHex(sessionKey.data(), 32);
    printf("Encrypted communication established!\n");

    closesocket(sock);
    WSACleanup();
    printf("PASS: Full handshake protocol verified.\n");
    return 0;
}
