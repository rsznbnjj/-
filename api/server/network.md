# 服务端网络层 API

## 概述

服务端使用多线程 Reactor 模型（epoll ET），支持多 IO 线程 + 逻辑线程池。所有业务通过 `PacketHandler` 回调分发。

## 模块架构

```
IO Thread (epoll ET, 默认4个)
  ├─ Acceptor::accept() → Connection → connections_ map
  ├─ handleRead: read → recvBuffer → parse packets → logicPool.post
  ├─ handleWrite: popSend → write → EPOLLOUT mod
  └─ removeConnection on close

Logic Thread Pool (默认8个)
  └─ packetHandler_(conn, header, body) ← 业务分发
```

## 核心 API

### 服务端初始化

`main.cpp` 中启动流程：

```cpp
// 1. 初始化日志
Logger::instance().init("logs");

// 2. 加载配置
Config::instance().load("config/server.json");

// 3. 加载/生成 ECDSA 签名密钥
EVP_PKEY* longTermKey = loadOrGenerateEcdsaKey(keyPath, keyPassword);

// 4. 初始化数据库
MysqlPool mysqlPool(mysqlCfg);
RedisPool redisPool(redisCfg);

// 5. 初始化业务处理器
HandshakeHandler handshakeHandler;
handshakeHandler.setLongTermKey(longTermKey);
AccountHandler accountHandler(userDao, redisPool, auditLogger);

// 6. 初始化服务端
TcpServer server;
server.init(host, port, ioThreads, logicThreads);

// 7. 注册包处理器
server.setPacketHandler([&](ConnectionPtr conn, const PacketHeader& header,
                             const std::vector<uint8_t>& body) {
    // 路由逻辑：
    //   - cmdId == 0: heartbeat, 忽略
    //   - cmdId 9001, 9003: handshakeHandler.processPacket()
    //   - cmdId 1001-1007: accountHandler.handle*()
    //   - 其他: 解密后分发
});

// 8. 启动事件循环
server.start();
```

### TcpServer API

| 方法 | 说明 |
|------|------|
| `init(host, port, ioThreads, logicThreads)` | 初始化，绑定监听 |
| `start()` | 启动事件循环 |
| `stop()` | 关闭服务端 |
| `setPacketHandler(handler)` | 注册包处理回调 |
| `sendPacket(conn, cmdId, body)` | 发送数据包 |
| `requestWrite(conn)` | 触发 EPOLLOUT 写入 |
| `disconnect(conn)` | 断开连接 |

### Connection API

| 方法 | 说明 |
|------|------|
| `fd()` | 获取套接字 |
| `state() / setState(s)` | 连接状态机 |
| `uid() / setUid(uid)` | 用户 ID（登录后设置） |
| `sessionId() / setSessionId(sid)` | Session ID |
| `sessionKey() / setSessionKey(key)` | AES 会话密钥 |
| `roomId() / setRoomId(rid)` | 当前房间 ID |
| `deviceFingerprint()` | 设备指纹 |
| `remoteAddr()` | 对端 IP 地址 |
| `acceptSeqNum(seqNum)` | 校验并接受 seqNum |
| `allocSendSeqNum()` | 分配发送序列号 |
| `recvBuffer()` | 接收缓冲区引用 |
| `pushSend(data) / popSend(out) / sendQueueEmpty()` | 发送队列操作 |
| `updateActiveTime() / isIdleFor(timeout)` | 活跃时间管理 |

### 连接状态机

```
Handshaking ──→ Authed ──→ InRoom ──→ InGame ──→ Closing
     │                                   │
     └──→ Closing (握手失败)          └──→ Closing
```

### HandshakeHandler API

| 方法 | 说明 |
|------|------|
| `setLongTermKey(key)` | 设置 ECDSA 长期签名私钥 |
| `serverFingerprint()` | 返回 "SHA256:..." 指纹字符串 |
| `processPacket(conn, header, body, outPlaintext)` | 处理握手或解密，返回是否成功 |
| `getCipher(fd)` | 获取连接对应的 SessionCipher 指针 |

### 包处理流程

```
read → recvBuffer
  ├─ decodeHeader → validateHeader
  │   ├─ fail → clear buffer, disconnect
  │   └─ pass → body 完整?
  │       ├─ no → break, wait for more data
  │       └─ yes →
  │           ├─ handshake state → processHandshakeMessage
  │           ├─ encrypted → processEncryptedMessage (decrypt)
  │           └─ plaintext → emit packetReceived
  └─ repeat (粘包处理)
```

## 配置项

| 配置键 | 类型 | 默认值 | 说明 |
|--------|------|--------|------|
| `server.host` | string | "0.0.0.0" | 监听地址 |
| `server.port` | int | 9527 | 监听端口 |
| `server.io_threads` | int | 4 | IO epoll 线程数 |
| `server.logic_threads` | int | 8 | 逻辑线程池大小 |
| `server.max_packet_bytes` | int | 1048576 | 最大包 Body 长度 |
| `security.ecdsa_private_key_path` | string | - | 签名私钥路径 |
| `security.ecdsa_private_key_pass_env` | string | "ECDSA_KEY_PASSWORD" | 私钥口令环境变量 |
| `security.ecdsa_key_id` | string | "server-key-2026-05" | 密钥标识 |

## 调用示例

### 初始化并启动服务端

```cpp
// 创建 TCP 服务端
gomoku::TcpServer server;
if (!server.init("0.0.0.0", 9527, 4, 8)) {
    LOG_CRITICAL("Failed to init TcpServer");
    return 1;
}

// 注册处理器
server.setPacketHandler([&](auto conn, const auto& header, const auto& body) {
    if (header.cmdId == 0) return; // heartbeat skip

    // 处理账户命令
    if (header.cmdId == 1001) {
        std::string plaintext(body.begin(), body.end());
        std::string resp = accountHandler.handleRegister(conn, plaintext, conn->remoteAddr());
        server.sendPacket(conn, header.cmdId, 
                         std::vector<uint8_t>(resp.begin(), resp.end()));
    }
});

server.start(); // 阻塞
```
