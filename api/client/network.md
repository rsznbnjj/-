# 客户端 NetworkManager API

## 概述

`NetworkManager` 是 Qt 客户端的核心网络组件，基于 `QTcpSocket`，管理 TCP 连接、ECDH 握手、AES-256-GCM 加解密、心跳和 seqNum。

**头文件：** `client/src/network/NetworkManager.h`
**基类：** `QObject`
**依赖：** `client/src/network/ProtocolCodec.h`, `client/src/crypto/*`

## 状态机

```
Disconnected ──→ Connecting ──→ Handshaking ──→ Connected
     ↑               │               │              │
     └───────────────┴───────────────┴──────────────┘
                         (Closing → Disconnected)
```

## 公开接口

### 生命周期

| 方法 | 说明 |
|------|------|
| `NetworkManager(QObject* parent = nullptr)` | 构造。初始化 QTcpSocket、心跳定时器（15s） |
| `~NetworkManager()` | 析构。调用 `disconnect()` |
| `setServerFingerprint(const std::string& fp)` | 设置服务端公钥指纹 "SHA256:..." |
| `connectToServer(const QString& host, uint16_t port)` | 连接服务端，自动开始握手 |
| `disconnect()` | 断开连接 |
| `sendPacket(uint16_t cmdId, const std::vector<uint8_t>& body)` | 发送业务包（自动加密或明文） |

### 状态查询

| 方法 | 返回值 | 说明 |
|------|--------|------|
| `state()` | `State` 枚举 | 当前连接状态 |
| `nextSendSeqNum()` | `uint32_t` | 下一个发包序列号 |
| `maxAcceptedSeqNum()` | `uint32_t` | 当前已接受的收包序列号 |
| `isEncrypted()` | `bool` | 是否已启用 AES-GCM 加密 |

### Signals

| Signal | 说明 |
|--------|------|
| `connected()` | TCP 连接建立，开始握手 |
| `handshakeDone()` | ECDH 握手完成，加密已启用 |
| `disconnected()` | 连接断开 |
| `packetReceived(quint16 cmdId, QByteArray body)` | 收到解密后的业务包 |
| `errorOccurred(const QString& errorMsg)` | 网络或协议错误 |

## 内部流程

### 连接与握手

```
connectToServer(host, port)
  → QTcpSocket::connectToHost()
  → onConnected() [signal]
    → state = Handshaking
    → heartbeatTimer.start(15s)
    → emit connected()
    → QTimer::singleShot(0, startHandshake) [延迟到下一事件循环]
      → CryptoSession.generateKeyPair()  // ECDH P-256
      → sendClientHello()
        → encode: keyLen(2) + pubKey(keyLen) + nonce(16)
        → sendRawPacket(CMD_CLIENT_HELLO=9001)
```

### 握手响应

```
← 收到 ServerHello(9002)
  → handleServerHello()
    → 解析: ephPubKey + serverLongTermPubKey + signature + serverNonce
    → 校验服务器指纹 (if serverFingerprint_ != "")
    → HandshakeCrypto.verifyServerSignature()   // ECDSA verify
    → CryptoSession.computeSharedSecret(serverEphemeralPubKey)
    → HandshakeCrypto.deriveSessionKey(sharedSecret)  // HKDF-SHA256
    → HandshakeCrypto.computeProof()  // HMAC-SHA256 proof
    → sendRawPacket(CMD_HANDSHAKE_FINISH=9003, proof)
    → cipher_ = new SessionCipher(sessionKey)
    → isEncrypted_ = true
    → state = Connected
    → emit handshakeDone()
```

### 业务包发送

```
sendPacket(cmdId, body)
  → seqNum = nextSendSeqNum_++
  → 如果 isEncrypted_:
      ciphertext = cipher_->encrypt(body, cmdId, seqNum)
      packet = ProtocolCodec::encode(cmdId, seqNum, ciphertext)
   否则:
      packet = ProtocolCodec::encode(cmdId, seqNum, body)
  → socket_->write(packet)
```

### 心跳

- 间隔：15 秒（`QTimer`）
- 发送：`sendPacket(0, empty)` — cmdId=0 表示心跳
- 握手期间不发送心跳（在 `onHeartbeat()` 中检查 `state != Connected`）

### 收包解析

```
onReadyRead()
  → recvBuffer 追加数据
  → processBuffer() 循环:
    → ProtocolCodec::decodeHeader() + validateHeader()
    → acceptSeqNum() 校验 (有符号比较)
    → 如果 state == Handshaking:
        processHandshakeMessage()
      else if isEncrypted_:
        processEncryptedMessage()  // cipher_->decrypt()
      else:
        emit packetReceived()
```

## 关键实现细节

### seqNum 回绕处理

```cpp
bool acceptSeqNum(uint32_t seqNum) {
    int32_t diff = static_cast<int32_t>(seqNum - maxAcceptedSeqNum_);
    if (diff > 0) { maxAcceptedSeqNum_ = seqNum; return true; }
    return false;
}
```

使用有符号比较，当 seqNum 从 0xFFFFFFFF 回绕到 0 时，
`(int32_t)(0 - 0xFFFFFFFF) = (int32_t)1 = 1 > 0`，正确接受。

### 加密包结构

```
发送: [Body] → SessionCipher::encrypt()
  → randomIV(12 bytes)
  → AES-256-GCM encrypt(plaintext, AAD=cmdId+seqNum+length)
  → IV + Ciphertext + Tag(16 bytes)
  → ProtocolCodec::encode(cmdId, seqNum, encryptedBody)

接收: ProtocolCodec::decode() → encryptedBody
  → IV(12) + Ciphertext + Tag(16)
  → SessionCipher::decrypt()  // 使用 AAD=cmdId+seqNum+encryptedLen
  → 返回 plaintext 或失败断开
```

### Qt 事件循环延迟写入

```cpp
// NetworkManager.cpp line 96
QTimer::singleShot(0, this, [this]() {
    startHandshake();
});
```

Qt on Windows 在 `connected()` 信号处理函数中直接写入可能不触发套接字发送。因此握手延迟到下一个事件循环。

## 使用示例

### 基本用法（LoginWidget）

```cpp
// 创建 NetworkManager
auto* nm = new NetworkManager(this);

// 连接信号
connect(nm, &NetworkManager::connected, this, [this]() {
    statusLabel->setText("正在加密握手...");
});
connect(nm, &NetworkManager::handshakeDone, this, [this]() {
    statusLabel->setText("已连接");
    loginBtn->setEnabled(true);
});
connect(nm, &NetworkManager::errorOccurred, this, [this](const QString& err) {
    statusLabel->setText("错误: " + err);
});
connect(nm, &NetworkManager::packetReceived, this,
        [](quint16 cmdId, const QByteArray& body) {
    // 处理响应
});

// 设置服务器指纹并连接
nm->setServerFingerprint("SHA256:9c454523...");
nm->connectToServer("192.168.84.129", 9527);

// 发送登录请求 (握手完成后)
QJsonObject req;
req["username"] = "player01";
req["password"] = "Pass1234";
QByteArray json = QJsonDocument(req).toJson(QJsonDocument::Compact);
nm->sendPacket(1002, std::vector<uint8_t>(json.begin(), json.end()));
```
