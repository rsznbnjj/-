#include "SessionCipher.h"

#include <openssl/evp.h>
#include <openssl/err.h>
#include <openssl/rand.h>

#include <cstring>

constexpr size_t SessionCipher::IV_LEN;
constexpr size_t SessionCipher::TAG_LEN;

#ifdef _WIN32
#include <winsock2.h>
#else
#include <arpa/inet.h>
#endif

SessionCipher::SessionCipher(const std::vector<uint8_t>& sessionKey)
    : sessionKey_(sessionKey)
{
}

std::vector<uint8_t> SessionCipher::buildAAD(uint16_t cmdId, uint32_t seqNum, uint32_t bodyLen) const
{
    std::vector<uint8_t> aad(2 + 4 + 4);
    uint16_t netCmdId  = htons(cmdId);
    uint32_t netSeqNum = htonl(seqNum);
    uint32_t netLen    = htonl(bodyLen);
    std::memcpy(aad.data(),      &netCmdId,  2);
    std::memcpy(aad.data() + 2,  &netSeqNum, 4);
    std::memcpy(aad.data() + 6,  &netLen,    4);
    return aad;
}

std::vector<uint8_t> SessionCipher::randomIV()
{
    std::vector<uint8_t> iv(IV_LEN);
    RAND_bytes(iv.data(), static_cast<int>(iv.size()));
    return iv;
}

std::vector<uint8_t> SessionCipher::encrypt(const std::vector<uint8_t>& plaintext,
                                             uint16_t cmdId,
                                             uint32_t seqNum) const
{
    std::vector<uint8_t> iv = randomIV();

    const uint32_t bodyLen = static_cast<uint32_t>(IV_LEN + plaintext.size() + TAG_LEN);
    std::vector<uint8_t> aad = buildAAD(cmdId, seqNum, bodyLen);

    std::vector<uint8_t> ciphertext(plaintext.size());
    std::vector<uint8_t> tag(TAG_LEN);

    EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
    if (!ctx) return {};

    int ret = EVP_EncryptInit_ex(ctx, EVP_aes_256_gcm(), nullptr, nullptr, nullptr);
    if (ret <= 0) { EVP_CIPHER_CTX_free(ctx); return {}; }

    ret = EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_IVLEN, static_cast<int>(IV_LEN), nullptr);
    if (ret <= 0) { EVP_CIPHER_CTX_free(ctx); return {}; }

    ret = EVP_EncryptInit_ex(ctx, nullptr, nullptr, sessionKey_.data(), iv.data());
    if (ret <= 0) { EVP_CIPHER_CTX_free(ctx); return {}; }

    int aadOutLen = 0;
    ret = EVP_EncryptUpdate(ctx, nullptr, &aadOutLen, aad.data(), static_cast<int>(aad.size()));
    if (ret <= 0) { EVP_CIPHER_CTX_free(ctx); return {}; }

    int outLen = 0;
    ret = EVP_EncryptUpdate(ctx, ciphertext.data(), &outLen,
                            plaintext.data(), static_cast<int>(plaintext.size()));
    if (ret <= 0) { EVP_CIPHER_CTX_free(ctx); return {}; }

    int finalLen = 0;
    ret = EVP_EncryptFinal_ex(ctx, ciphertext.data() + outLen, &finalLen);
    if (ret <= 0) { EVP_CIPHER_CTX_free(ctx); return {}; }

    ret = EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_GET_TAG, static_cast<int>(TAG_LEN), tag.data());
    if (ret <= 0) { EVP_CIPHER_CTX_free(ctx); return {}; }

    EVP_CIPHER_CTX_free(ctx);

    std::vector<uint8_t> result;
    result.reserve(IV_LEN + ciphertext.size() + TAG_LEN);
    result.insert(result.end(), iv.begin(), iv.end());
    result.insert(result.end(), ciphertext.begin(), ciphertext.end());
    result.insert(result.end(), tag.begin(), tag.end());
    return result;
}

std::vector<uint8_t> SessionCipher::decrypt(const std::vector<uint8_t>& encrypted,
                                             uint16_t cmdId,
                                             uint32_t seqNum) const
{
    if (encrypted.size() < IV_LEN + TAG_LEN) return {};

    const uint8_t* iv   = encrypted.data();
    const uint8_t* ct   = encrypted.data() + IV_LEN;
    const uint8_t* tag  = encrypted.data() + encrypted.size() - TAG_LEN;
    size_t ctLen        = encrypted.size() - IV_LEN - TAG_LEN;

    const uint32_t bodyLen = static_cast<uint32_t>(encrypted.size());
    std::vector<uint8_t> aad = buildAAD(cmdId, seqNum, bodyLen);

    std::vector<uint8_t> plaintext(ctLen);

    EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
    if (!ctx) return {};

    int ret = EVP_DecryptInit_ex(ctx, EVP_aes_256_gcm(), nullptr, nullptr, nullptr);
    if (ret <= 0) { EVP_CIPHER_CTX_free(ctx); return {}; }

    ret = EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_IVLEN, static_cast<int>(IV_LEN), nullptr);
    if (ret <= 0) { EVP_CIPHER_CTX_free(ctx); return {}; }

    ret = EVP_DecryptInit_ex(ctx, nullptr, nullptr, sessionKey_.data(), iv);
    if (ret <= 0) { EVP_CIPHER_CTX_free(ctx); return {}; }

    int aadOutLen = 0;
    ret = EVP_DecryptUpdate(ctx, nullptr, &aadOutLen, aad.data(), static_cast<int>(aad.size()));
    if (ret <= 0) { EVP_CIPHER_CTX_free(ctx); return {}; }

    int outLen = 0;
    ret = EVP_DecryptUpdate(ctx, plaintext.data(), &outLen, ct, static_cast<int>(ctLen));
    if (ret <= 0) { EVP_CIPHER_CTX_free(ctx); return {}; }

    ret = EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_TAG, static_cast<int>(TAG_LEN),
                               const_cast<uint8_t*>(tag));
    if (ret <= 0) { EVP_CIPHER_CTX_free(ctx); return {}; }

    int finalLen = 0;
    ret = EVP_DecryptFinal_ex(ctx, plaintext.data() + outLen, &finalLen);

    EVP_CIPHER_CTX_free(ctx);

    if (ret <= 0) return {};

    size_t totalLen = static_cast<size_t>(outLen) + static_cast<size_t>(finalLen);
    plaintext.resize(totalLen);
    return plaintext;
}
