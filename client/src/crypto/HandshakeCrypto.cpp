#include "HandshakeCrypto.h"

#include <openssl/evp.h>
#include <openssl/ec.h>
#include <openssl/obj_mac.h>
#include <openssl/hmac.h>
#include <openssl/sha.h>
#include <openssl/rand.h>
#include <openssl/err.h>

#include <cstring>
#include <sstream>
#include <iomanip>

std::vector<uint8_t> HandshakeCrypto::deriveSessionKey(const std::vector<uint8_t>& sharedSecret)
{
    const uint8_t info[] = "gomoku-session-key-v1";
    const size_t infoLen = sizeof(info) - 1;

    // HKDF-Extract: PRK = HMAC-SHA256(empty salt, IKM=sharedSecret)
    std::vector<uint8_t> prk(32);
    unsigned int prkLen = 32;
    HMAC(EVP_sha256(), nullptr, 0,
         sharedSecret.data(), sharedSecret.size(),
         prk.data(), &prkLen);

    // HKDF-Expand: T(1) = HMAC-SHA256(PRK, info || 0x01)
    std::vector<uint8_t> input;
    input.reserve(infoLen + 1);
    input.insert(input.end(), info, info + infoLen);
    input.push_back(0x01);

    std::vector<uint8_t> okm(32);
    unsigned int okmLen = 32;
    HMAC(EVP_sha256(), prk.data(), prkLen,
         input.data(), input.size(),
         okm.data(), &okmLen);
    okm.resize(okmLen);
    return okm;
}

std::vector<uint8_t> HandshakeCrypto::computeProof(
    const std::vector<uint8_t>& sessionKey,
    const std::vector<uint8_t>& clientPubKey,
    const std::vector<uint8_t>& serverPubKey,
    const std::vector<uint8_t>& clientNonce,
    const std::vector<uint8_t>& serverNonce)
{
    const uint8_t ctxStr[] = "gomoku-handshake";

    std::vector<uint8_t> transcript;
    transcript.insert(transcript.end(), ctxStr, ctxStr + sizeof(ctxStr) - 1);
    transcript.insert(transcript.end(), clientPubKey.begin(), clientPubKey.end());
    transcript.insert(transcript.end(), serverPubKey.begin(), serverPubKey.end());
    transcript.insert(transcript.end(), clientNonce.begin(), clientNonce.end());
    transcript.insert(transcript.end(), serverNonce.begin(), serverNonce.end());

    std::vector<uint8_t> proof(32);
    unsigned int proofLen = 32;
    HMAC(EVP_sha256(),
         sessionKey.data(), static_cast<int>(sessionKey.size()),
         transcript.data(), transcript.size(),
         proof.data(), &proofLen);

    proof.resize(proofLen);
    return proof;
}

static std::vector<uint8_t> buildSignTranscript(
    const std::vector<uint8_t>& clientPubKey,
    const std::vector<uint8_t>& serverEphemeralPubKey,
    const std::vector<uint8_t>& clientNonce,
    const std::vector<uint8_t>& serverNonce)
{
    const uint8_t ctxStr[] = "gomoku-handshake-sign";

    std::vector<uint8_t> transcript;
    transcript.insert(transcript.end(), ctxStr, ctxStr + sizeof(ctxStr) - 1);
    transcript.insert(transcript.end(), clientPubKey.begin(), clientPubKey.end());
    transcript.insert(transcript.end(), serverEphemeralPubKey.begin(), serverEphemeralPubKey.end());
    transcript.insert(transcript.end(), clientNonce.begin(), clientNonce.end());
    transcript.insert(transcript.end(), serverNonce.begin(), serverNonce.end());
    return transcript;
}

bool HandshakeCrypto::verifyServerSignature(
    const std::vector<uint8_t>& serverPubKey,
    const std::vector<uint8_t>& signatureDer,
    const std::vector<uint8_t>& clientPubKey,
    const std::vector<uint8_t>& serverEphemeralPubKey,
    const std::vector<uint8_t>& clientNonce,
    const std::vector<uint8_t>& serverNonce)
{
    // Create EVP_PKEY from raw server public key (65-byte uncompressed point: 04||x||y for P-256)
    // EVP_PKEY_new_raw_public_key_ex is unreliable across OpenSSL 3.x versions for EC keys.
    // Use the older but more compatible EC_KEY + oct2key + EVP_PKEY_assign approach.
    EVP_PKEY* pubKey = nullptr;
    EC_KEY* eckey = EC_KEY_new_by_curve_name(NID_X9_62_prime256v1);
    if (eckey) {
        if (EC_KEY_oct2key(eckey, serverPubKey.data(), serverPubKey.size(), nullptr)) {
            pubKey = EVP_PKEY_new();
            if (pubKey && EVP_PKEY_assign_EC_KEY(pubKey, eckey) <= 0) {
                EVP_PKEY_free(pubKey);
                pubKey = nullptr;
            }
        }
        if (!pubKey) EC_KEY_free(eckey);
    }
    if (!pubKey) return false;

    std::vector<uint8_t> transcript = buildSignTranscript(
        clientPubKey, serverEphemeralPubKey, clientNonce, serverNonce);

    EVP_MD_CTX* mdctx = EVP_MD_CTX_new();
    if (!mdctx) { EVP_PKEY_free(pubKey); return false; }

    int ret = EVP_DigestVerifyInit(mdctx, nullptr, EVP_sha256(), nullptr, pubKey);
    if (ret <= 0) {
        EVP_MD_CTX_free(mdctx);
        EVP_PKEY_free(pubKey);
        return false;
    }

    ret = EVP_DigestVerify(mdctx, signatureDer.data(), signatureDer.size(),
                           transcript.data(), transcript.size());

    EVP_MD_CTX_free(mdctx);
    EVP_PKEY_free(pubKey);

    return ret == 1;
}

std::string HandshakeCrypto::keyFingerprint(const std::vector<uint8_t>& pubKeyRaw)
{
    uint8_t hash[SHA256_DIGEST_LENGTH];
    SHA256(pubKeyRaw.data(), pubKeyRaw.size(), hash);

    std::ostringstream oss;
    oss << "SHA256:";
    for (int i = 0; i < SHA256_DIGEST_LENGTH; ++i) {
        oss << std::hex << std::setfill('0') << std::setw(2) << static_cast<int>(hash[i]);
    }
    return oss.str();
}

std::vector<uint8_t> HandshakeCrypto::generateNonce(size_t length)
{
    std::vector<uint8_t> nonce(length);
    RAND_bytes(nonce.data(), static_cast<int>(nonce.size()));
    return nonce;
}
