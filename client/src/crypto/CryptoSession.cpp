#include "CryptoSession.h"

#include <openssl/evp.h>
#include <openssl/ec.h>
#include <openssl/obj_mac.h>
#include <openssl/core_names.h>
#include <openssl/err.h>

#include <cstring>

CryptoSession::CryptoSession()
    : keyPair_(nullptr)
{
}

CryptoSession::~CryptoSession()
{
    if (keyPair_) {
        EVP_PKEY_free(keyPair_);
        keyPair_ = nullptr;
    }
}

bool CryptoSession::generateKeyPair()
{
    if (keyPair_) {
        EVP_PKEY_free(keyPair_);
        keyPair_ = nullptr;
    }

    EVP_PKEY_CTX* ctx = EVP_PKEY_CTX_new_id(EVP_PKEY_EC, nullptr);
    if (!ctx) return false;

    bool ok = false;
    int ret = EVP_PKEY_keygen_init(ctx);
    if (ret <= 0) goto cleanup;

    ret = EVP_PKEY_CTX_set_ec_paramgen_curve_nid(ctx, NID_X9_62_prime256v1);
    if (ret <= 0) goto cleanup;

    ret = EVP_PKEY_keygen(ctx, &keyPair_);
    if (ret <= 0) goto cleanup;

    ok = true;

cleanup:
    EVP_PKEY_CTX_free(ctx);
    return ok;
}

std::vector<uint8_t> CryptoSession::getPublicKey() const
{
    if (!keyPair_) return {};

    size_t len = 0;
    if (!EVP_PKEY_get_octet_string_param(keyPair_, OSSL_PKEY_PARAM_PUB_KEY, nullptr, 0, &len)) {
        return {};
    }
    std::vector<uint8_t> key(len);
    if (!EVP_PKEY_get_octet_string_param(keyPair_, OSSL_PKEY_PARAM_PUB_KEY, key.data(), len, &len)) {
        return {};
    }
    return key;
}

std::vector<uint8_t> CryptoSession::computeSharedSecret(const std::vector<uint8_t>& peerPubKey) const
{
    if (!keyPair_ || peerPubKey.empty()) return {};

    EVP_PKEY_CTX* pctx = EVP_PKEY_CTX_new_id(EVP_PKEY_EC, nullptr);
    if (!pctx) return {};

    EVP_PKEY* peerKey = nullptr;
    int ret = EVP_PKEY_fromdata_init(pctx);
    if (ret <= 0) { EVP_PKEY_CTX_free(pctx); return {}; }

    OSSL_PARAM params[3];
    params[0] = OSSL_PARAM_construct_utf8_string(OSSL_PKEY_PARAM_GROUP_NAME,
                                                  const_cast<char*>("prime256v1"), 0);
    params[1] = OSSL_PARAM_construct_octet_string(OSSL_PKEY_PARAM_PUB_KEY,
                                                   const_cast<uint8_t*>(peerPubKey.data()),
                                                   peerPubKey.size());
    params[2] = OSSL_PARAM_construct_end();

    ret = EVP_PKEY_fromdata(pctx, &peerKey, EVP_PKEY_PUBLIC_KEY, params);
    EVP_PKEY_CTX_free(pctx);
    if (ret <= 0 || !peerKey) return {};

    EVP_PKEY_CTX* deriveCtx = EVP_PKEY_CTX_new(keyPair_, nullptr);
    if (!deriveCtx) {
        EVP_PKEY_free(peerKey);
        return {};
    }

    std::vector<uint8_t> secret;
    size_t secretLen = 0;
    ret = EVP_PKEY_derive_init(deriveCtx);
    if (ret <= 0) goto cleanup;

    ret = EVP_PKEY_derive_set_peer(deriveCtx, peerKey);
    if (ret <= 0) goto cleanup;

    ret = EVP_PKEY_derive(deriveCtx, nullptr, &secretLen);
    if (ret <= 0) goto cleanup;

    secret.resize(secretLen);
    ret = EVP_PKEY_derive(deriveCtx, secret.data(), &secretLen);
    if (ret <= 0) {
        secret.clear();
        goto cleanup;
    }
    secret.resize(secretLen);

cleanup:
    EVP_PKEY_CTX_free(deriveCtx);
    EVP_PKEY_free(peerKey);
    return secret;
}

void CryptoSession::setSessionKey(const std::vector<uint8_t>& key)
{
    sessionKey_ = key;
}
