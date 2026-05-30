#ifndef GOMOKU_CLIENT_SESSION_CIPHER_H
#define GOMOKU_CLIENT_SESSION_CIPHER_H

#include <cstdint>
#include <vector>

class SessionCipher {
public:
    explicit SessionCipher(const std::vector<uint8_t>& sessionKey);

    SessionCipher(const SessionCipher&) = delete;
    SessionCipher& operator=(const SessionCipher&) = delete;

    std::vector<uint8_t> encrypt(const std::vector<uint8_t>& plaintext,
                                  uint16_t cmdId,
                                  uint32_t seqNum) const;

    std::vector<uint8_t> decrypt(const std::vector<uint8_t>& encrypted,
                                  uint16_t cmdId,
                                  uint32_t seqNum) const;

private:
    std::vector<uint8_t> sessionKey_;

    static constexpr size_t IV_LEN  = 12;
    static constexpr size_t TAG_LEN = 16;

    std::vector<uint8_t> buildAAD(uint16_t cmdId, uint32_t seqNum, uint32_t bodyLen) const;
    static std::vector<uint8_t> randomIV();
};

#endif
