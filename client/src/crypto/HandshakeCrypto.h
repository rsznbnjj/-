#ifndef GOMOKU_CLIENT_HANDSHAKE_CRYPTO_H
#define GOMOKU_CLIENT_HANDSHAKE_CRYPTO_H

#include <cstdint>
#include <string>
#include <vector>

class HandshakeCrypto {
public:
    static std::vector<uint8_t> deriveSessionKey(const std::vector<uint8_t>& sharedSecret);

    static std::vector<uint8_t> computeProof(
        const std::vector<uint8_t>& sessionKey,
        const std::vector<uint8_t>& clientPubKey,
        const std::vector<uint8_t>& serverPubKey,
        const std::vector<uint8_t>& clientNonce,
        const std::vector<uint8_t>& serverNonce);

    static bool verifyServerSignature(
        const std::vector<uint8_t>& serverPubKey,
        const std::vector<uint8_t>& signatureDer,
        const std::vector<uint8_t>& clientPubKey,
        const std::vector<uint8_t>& serverEphemeralPubKey,
        const std::vector<uint8_t>& clientNonce,
        const std::vector<uint8_t>& serverNonce);

    static std::string keyFingerprint(const std::vector<uint8_t>& pubKeyRaw);

    static std::vector<uint8_t> generateNonce(size_t length = 16);

private:
    HandshakeCrypto() = delete;
};

#endif
