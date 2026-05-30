#ifndef GOMOKU_CLIENT_CRYPTO_SESSION_H
#define GOMOKU_CLIENT_CRYPTO_SESSION_H

#include <cstdint>
#include <vector>
#include <memory>

struct evp_pkey_st;
typedef struct evp_pkey_st EVP_PKEY;

class CryptoSession {
public:
    CryptoSession();
    ~CryptoSession();

    CryptoSession(const CryptoSession&) = delete;
    CryptoSession& operator=(const CryptoSession&) = delete;

    bool generateKeyPair();

    std::vector<uint8_t> getPublicKey() const;

    std::vector<uint8_t> computeSharedSecret(const std::vector<uint8_t>& peerPubKey) const;

    void setSessionKey(const std::vector<uint8_t>& key);
    const std::vector<uint8_t>& sessionKey() const { return sessionKey_; }
    bool hasSessionKey() const { return !sessionKey_.empty(); }

    EVP_PKEY* evpKey() const { return keyPair_; }

private:
    EVP_PKEY* keyPair_;
    std::vector<uint8_t> sessionKey_;
};

#endif
