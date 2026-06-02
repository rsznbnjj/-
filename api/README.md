# Gomoku Online — API 接口文档

## 概述

本文档提供五子棋网络对战平台（C/S 架构）的完整 API 说明。涵盖客户端和服务端的模块接口、通信协议、调用示例。

### 项目结构

| 模块 | 路径 | 说明 |
|------|------|------|
| 服务端 | `/opt/project/server/` | C++11, Linux, epoll, 多线程 Reactor |
| 客户端 | `client/` + `gomoku_client_gui/` | Qt 5.15.2, Windows |
| 协议定义 | `proto/gomoku_defs.h` | 共享 C++ 枚举头文件（命令码 + 错误码） |

### 运行环境

| 参数 | 值 |
|------|-----|
| 服务器地址 | `192.168.84.129` |
| 服务器端口 | `9527` |
| 服务端指纹 | `SHA256:9c454523bb13e9fdb164ddb7388164a8a58a94a3ec014f2274f63f25c27c927d` |
| 通信协议 | TCP 长连接，13 字节包头 + JSON Body（握手后 AES-256-GCM 加密） |
| 加密方案 | ECDH P-256 + HKDF-SHA256 + AES-256-GCM + ECDSA 签名 |
| 心跳间隔 | 15 秒 |

## 文档索引

### 协议基础

| 文档 | 说明 |
|------|------|
| [shared/protocol.md](shared/protocol.md) | 包格式、命令码、错误码、seqNum 规则 |

### 服务端 API

| 文档 | 说明 |
|------|------|
| [server/network.md](server/network.md) | 服务端网络层 API：TcpServer、Connection、HandshakeHandler |
| [server/account.md](server/account.md) | 账户模块 API：注册、登录、验证码、密码重置/修改、登出 |

### 客户端 API

| 文档 | 说明 |
|------|------|
| [client/network.md](client/network.md) | NetworkManager：连接、握手、加解密、心跳、seqNum |
| [client/crypto.md](client/crypto.md) | 加密模块：CryptoSession、SessionCipher、HandshakeCrypto |
| [client/protocol_codec.md](client/protocol_codec.md) | 协议编解码：ProtocolCodec |
| [client/gui.md](client/gui.md) | GUI 组件：LoginWidget、RegisterWidget、ForgotPwdWidget、GameMainWindow、ChangePasswordDialog |

## 快速开始

### 服务端启动

```bash
# 远程服务器 (Linux)
cd /opt/project/build
cmake .. && make -j$(nproc) gomoku_server
cd /opt/project/server
./build/server/gomoku_server
```

### 客户端构建

```bash
# Windows (Qt 5.15.2 + MSVC 2019)
cd build_client
cmake .. -G "Visual Studio 16 2019" -A x64
cmake --build . --target gomoku_client --config Release
```

## 协议速览

```
客户端 → 服务端: [TCP连接]
客户端 → 服务端: CMD_CLIENT_HELLO (9001) [ECDH公钥 + Nonce]
服务端 → 客户端: CMD_SERVER_HELLO (9002) [临时公钥 + 长期公钥 + ECDSA签名 + Nonce]
客户端 → 服务端: CMD_HANDSHAKE_FINISH (9003) [HMAC-SHA256 proof]
  ← encryption enabled (AES-256-GCM)
客户端 → 服务端: CMD_LOGIN (1002) [加密 JSON]
服务端 → 客户端: {code:0, sessionId, userInfo} [加密 JSON]
```

> 完整命令码和错误码见 [shared/protocol.md](shared/protocol.md)。

## 版本

| 版本 | 日期 | 说明 |
|------|------|------|
| v0.3.0 | 2026-05 | Phase 1-2 完成：网络模块 + 账户系统 + 客户端 GUI |
