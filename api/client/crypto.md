# 客户端加密模块 API

## 概述

客户端加密模块包含三个核心类，用于 ECDH 密钥协商、HKDF 密钥派生、AES-256-GCM 加解密和 ECDSA 签名验证。

## CryptoSession

**头文件：** `client/src/crypto/CryptoSession.h`
**依赖：** OpenSSL 3.x (EVP API)

ECDH 密钥交换封装，使用 secp256r1 (P-256) 曲线。

### 公开接口

| 方法 | 返回值 | 说明 |
|------|--------|------|
| `CryptoSession()` | - | 构造，keyPair_ 初始为 nullptr |
| `~CryptoSession()` | - | 析构，释放 EVP_PKEY |
| `generateKeyPair()` | `bool` | 生成 ECDH P-256 密钥对 |
| `getPublicKey()` | `vector<uint8_t>` | 获取公钥（65字节未压缩格式 04\|x\|y） |
| `computeSharedSecret(peerPubKey)` | `vector<uint8_t>` | 计算 ECDH 共享密钥（32字节） |
| `setSessionKey(key)` | `void` | 存储 HKDF 派生后的会话密钥 |
| `sessionKey()` | `const vector<uint8_t>&` | 获取会话密钥 |
| `hasSessionKey()` | `bool` | 是否已有会话密钥 |
| `evpKey()` | `EVP_PKEY*` | 获取 OpenSSL 密钥对象 |

### 实现细节

- 曲线：`NID_X9_62_prime256v1` (secp256r1)
- 公钥编码：未压缩点（04 \|\| X(32) \|\| Y(32)）
- 共享密钥计算使用 `EVP_PKEY_derive`
- 对端公钥从原始字节构建：`EVP_PKEY_fromdata` + `OSSL_PARAM`

### 使用示例

```cpp
CryptoSession session;
session.generateKeyPair();

// 获取公钥发送给服务器
std::vector<uint8_t> pubKey = session.getPublicKey();

// 构造对端公钥并计算共享密钥
std::vector<uint8_t> sharedSecret = session.computeSharedSecret(peerPubKey);

// 保存派生后的会话密钥
std::vector<uint8_t> sessionKey = HandshakeCrypto::deriveSessionKey(sharedSecret);
session.setSessionKey(sessionKey);
```

## SessionCipher

**头文件：** `client/src/crypto/SessionCipher.h`

AES-256-GCM 加解密，使用 `cmdId + seqNum + bodyLen` 作为 AAD。

### 公开接口

| 方法 | 返回值 | 说明 |
|------|--------|------|
| `SessionCipher(sessionKey)` | - | 构造，传入 32 字节会话密钥 |
| `encrypt(plaintext, cmdId, seqNum)` | `vector<uint8_t>` | 加密，返回 IV(12)+密文+Tag(16) |
| `decrypt(encrypted, cmdId, seqNum)` | `vector<uint8_t>` | 解密，失败返回空 vector |

### 加密输出格式

```
IV(12 bytes) + Ciphertext(N bytes) + GCM Tag(16 bytes)
```

### AAD 构建

```cpp
// AAD = cmdId(2) + seqNum(4) + bodyLen(4)，全部网络字节序
// bodyLen = IV_LEN + ciphertext_len + TAG_LEN
std::vector<uint8_t> buildAAD(uint16_t cmdId, uint32_t seqNum, uint32_t bodyLen);
```

### 使用示例

```cpp
std::vector<uint8_t> key(32); // 从 HKDF 获取
SessionCipher cipher(key);

// 加密
std::vector<uint8_t> plaintext = ...;
auto encrypted = cipher.encrypt(plaintext, 1002, 1);

// 解密
auto decrypted = cipher.decrypt(encrypted, 1002, 1);
if (decrypted.empty()) {
    // 解密失败（篡改或密钥错误）
}
```

## HandshakeCrypto

**头文件：** `client/src/crypto/HandshakeCrypto.h`

握手阶段的密码学工具函数（静态类）。

### 公开接口

| 方法 | 返回值 | 说明 |
|------|--------|------|
| `deriveSessionKey(sharedSecret)` | `vector<uint8_t>` | HKDF-SHA256 派生 32 字节会话密钥 |
| `computeProof(sessionKey, clientPubKey, serverPubKey, clientNonce, serverNonce)` | `vector<uint8_t>` | 计算握手完成证明 (HMAC-SHA256) |
| `verifyServerSignature(serverPubKey, signatureDer, clientPubKey, serverEphemeralPubKey, clientNonce, serverNonce)` | `bool` | 验证服务端 ECDSA 签名 |
| `keyFingerprint(pubKeyRaw)` | `string` | 计算公钥 SHA256 指纹 "SHA256:..." |
| `generateNonce(length)` | `vector<uint8_t>` | 生成密码学安全随机数 |

### HKDF 派生流程

```cpp
// HKDF-Extract: PRK = HMAC-SHA256("", sharedSecret)
// HKDF-Expand: OKM = HMAC-SHA256(PRK, "gomoku-session-key-v1" || 0x01)
// 输出 32 字节
```

### 握手证明计算

```cpp
// proof = HMAC-SHA256(sessionKey, transcript)
// transcript = "gomoku-handshake" || clientPubKey || serverEphemeralPubKey
//              || clientNonce || serverNonce
```

### 签名验证

```cpp
// 1. 从 65 字节原始公钥构建 EC_KEY
// 2. 构建签名摘要: "gomoku-handshake-sign" || clientPubKey 
//    || serverEphemeralPubKey || clientNonce || serverNonce
// 3. ECDSA_verify(sha256(transcript), signature)
```

### 使用示例

```cpp
// 派生会话密钥
std::vector<uint8_t> sessionKey = HandshakeCrypto::deriveSessionKey(sharedSecret);

// 计算握手证明
std::vector<uint8_t> proof = HandshakeCrypto::computeProof(
    sessionKey, clientPubKey, serverPubKey, clientNonce, serverNonce);

// 验证服务端签名
bool ok = HandshakeCrypto::verifyServerSignature(
    serverLongTermPubKey, signature,
    clientPubKey, serverEphemeralPubKey,
    clientNonce, serverNonce);

// 计算指纹
std::string fp = HandshakeCrypto::keyFingerprint(pubKey);
// 输出: "SHA256:9c454523bb13e9fdb164ddb7388164a8a58a94a3ec014f2274f63f25c27c927d"
```
