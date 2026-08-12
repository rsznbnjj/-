<p align="center">
  <h1 align="center">Gomoku Online — 五子棋在线对战平台</h1>
  <p align="center">
    <b>AI五子棋双人在线对战 · C/S 架构 · 全链路加密通信</b>
  </p>
</p>

<p align="center">
  <img src="https://img.shields.io/badge/language-C%2B%2B11-blue" alt="C++11">
  <img src="https://img.shields.io/badge/client-Qt%205.15.2-green" alt="Qt 5.15.2">
  <img src="https://img.shields.io/badge/server-Linux%20epoll-orange" alt="Linux epoll">
  <img src="https://img.shields.io/badge/encryption-ECDH%20%2B%20AES--256--GCM-red" alt="Encryption">
  <img src="https://img.shields.io/badge/database-MySQL%20%2B%20Redis-lightblue" alt="Database">
</p>

---

## 📖 项目简介

**Gomoku Online** 是一个基于 **C/S 架构**的五子棋在线对战平台。玩家通过 Qt 客户端注册登录，可以创建/加入房间与好友实时对战，也可以与内置 AI 进行离线对局；服务端基于 Linux epoll 多线程 Reactor 模型，承载账号、房间、对局、排行榜等业务。

> 🔒 通信安全是核心设计：TCP 握手采用 **ECDH P-256 密钥协商 + 服务端 ECDSA 签名认证**，会话数据以 **AES-256-GCM** 加密传输，每条业务包携带递增 `seqNum` 作为 GCM 附加认证数据（AAD）并防重放。

---

## ✨ 核心特性

### 客户端（Qt 5.15.2 · Windows）

- **完整账号体系** — 注册、登录、忘记密码、修改密码，支持验证码流程
- **大厅系统** — 房间列表浏览、创建房间（可设密码）、在线玩家排行
- **实时对战** — 创建/加入房间双人对弈，棋盘落子实时同步
- **AI 离线对局** — 无需联网即可与内置 AI 对战练习
- **精致 UI** — 无边框自定义标题栏、毛玻璃弹窗、圆角渐变背景、排行榜自定义绘制

### 服务端（C++11 · Linux）

- **多线程 Reactor 网络模型** — 多 IO epoll 线程（边沿触发）+ 固定大小逻辑线程池
- **自定义二进制协议** — 13 字节包头（magic / version / length / cmdId / seqNum）+ JSON 包体，支持粘包/半包处理
- **全链路加密** — ECDH P-256 密钥协商、HKDF-SHA256 派生、AES-256-GCM 会话加密、ECDSA 服务端签名防中间人
- **数据层** — MySQL 连接池 + Redis 连接池（含 RAII Guard），用户/房间/对局记录/商城 DAO
- **业务完整性** — 房间状态机与对局状态机联动、金币每日上限、对局结算并发安全、安全审计日志

---

## 🏗 技术架构

| 层 | 技术栈 |
|---|---|
| **客户端 UI** | Qt 5.15.2 Widgets（Windows） |
| **客户端网络** | Qt Network + 自研 `NetworkManager` / `ProtocolCodec` |
| **客户端加密** | OpenSSL：`CryptoSession`（ECDH）/ `SessionCipher`（AES-256-GCM）/ `HandshakeCrypto` |
| **服务端网络** | Linux epoll（ET）· 多 IO 线程 + 逻辑线程池 · `Acceptor` / `EpollManager` / `TcpServer` |
| **服务端加密** | ECDH P-256 · HKDF-SHA256 · AES-256-GCM · ECDSA 签名认证 |
| **服务端业务** | 握手 / 账户 / 房间 / 对局 / 商城 Handler |
| **数据存储** | MySQL（业务数据）+ Redis（会话 / 在线状态） |
| **协议定义** | `proto/gomoku_defs.h`（命令码 + 错误码共享枚举） |
| **构建** | CMake（客户端）/ `make`（服务端） |

### 通信协议

```
┌─────────────── 客户端（Qt / Windows） ───────────────┐      ┌─────────────── 服务端（Linux） ───────────────┐
│  LoginWidget / LobbyWidget / RoomWidget / AiDuel     │      │   Acceptor → EpollManager（多 IO 线程）        │
│         │                                            │      │            ↓                                │
│  NetworkManager  ── TCP 长连接 9527 端口 ──────────  │ ───→ │   TcpServer（Reactor）→ 逻辑线程池            │
│  ProtocolCodec（13B 包头 + JSON Body）               │      │            ↓                                │
│  CryptoSession / SessionCipher（AES-256-GCM）        │  ←──  │   HandshakeHandler / AccountHandler / ...   │
└──────────────────────────────────────────────────────┘      │            ↓                                │
                                                               │   UserDao / RoomDao / GameRecordDao          │
                                                               │   MysqlPool（MySQL）· RedisPool（Redis）     │
                                                               └─────────────────────────────────────────────┘
```

- **握手流程**：`ClientHello → ServerHello（含 ECDSA 签名 + 指纹）→ HandshakeFinish`，协商会话密钥
- **会话加密**：AES-256-GCM，以 `cmdId + seqNum + length` 作为 AAD；`seqNum` 单调递增，有符号回绕比较防重放
- **心跳保活**：15 秒心跳，空闲超时自动断开

---

## 📁 项目结构

```
AI项目/
├── CMakeLists.txt            # 根构建（BUILD_CLIENT / BUILD_SERVER 开关）
├── AGENTS.md                 # 开发约束、文档索引、编码前必读
├── PROJECT_MAP.md            # 全项目文件导航
├── proto/                    # 共享协议：gomoku.proto、gomoku_defs.h（命令码+错误码）
├── client/                   # 客户端底层库
│   ├── src/network/          #   ProtocolCodec、NetworkManager
│   ├── src/crypto/           #   CryptoSession、SessionCipher、HandshakeCrypto
│   └── tests/
├── gomoku_client_gui/        # Qt 客户端界面（LoginWidget / LobbyWidget / RoomWidget
│   │                         #   / AiDuelWidget / CreateRoomDialog / RankItemDelegate …）
│   └── main.cpp
├── server/                   # 服务端（远程 Linux 部署）
│   ├── src/network/          #   TcpServer、Connection、Acceptor、EpollManager、LogicThreadPool
│   ├── src/crypto/           #   握手加密、会话加密
│   ├── src/handler/          #   HandshakeHandler、AccountHandler 等业务处理器
│   ├── src/db/               #   MysqlPool、RedisPool、UserDao、RoomDao、GameRecordDao、ShopDao
│   ├── src/common/           #   Config、Logger
│   ├── config/               #   配置模板（实际运行配置不入库）
│   └── sql/schema.sql        # 建表脚本（users / rooms / game_records / shop_items …）
├── api/                      # API 接口文档（协议、服务端、客户端）
└── 第二版/                   # 按模块拆分的 23 份设计文档（project / server / client / shared / ops）
```

---

## 🚀 快速开始

### 客户端（Windows + Qt 5.15.2）

```bash
# 独立构建 GUI 客户端
cd gomoku_client_gui
mkdir build && cd build
cmake .. -DCMAKE_PREFIX_PATH=D:/Qt/5.15.2/msvc2019_64
cmake --build . --config Release
```

构建产物 `gomoku_client.exe` 启动后即可连接服务端，或直接进入 **AI 离线对局** 体验下棋。

### 服务端（Linux）

```bash
# 依赖：g++11、CMake、MySQL、Redis、OpenSSL
cd server
mkdir build && cd build
cmake ..
make -j$(nproc) gomoku_server
```

按 `server/config/server.example.conf` 生成实际配置（数据库密码建议通过环境变量注入），`schema.sql` 初始化数据库后启动。

### 测试

```bash
# 服务端单元测试（ctest）
make -j$(nproc) && ctest
# 网络模块：17 个用例（ProtocolCodec 编解码、Connection 状态机、seqNum 回绕…）
```

---

## 📚 文档导航

| 文档 | 说明 |
|---|---|
| [`AGENTS.md`](AGENTS.md) | 项目概要、开发约束、开发顺序（8 个 Phase） |
| [`PROJECT_MAP.md`](PROJECT_MAP.md) | 全项目文件导航 |
| [`api/README.md`](api/README.md) | API 接口总览（协议 / 服务端 / 客户端） |
| [`第二版/project/00_项目概述.md`](第二版/project/00_项目概述.md) | 项目总体设计概述 |
| [`第二版/shared/14_通信协议模块.md`](第二版/shared/14_通信协议模块.md) | 完整通信协议定义 |
| [`server/config/server.example.conf`](server/config/server.example.conf) | 服务端配置模板 |

---

## 🗺 开发状态

| 阶段 | 内容 | 状态 |
|------|------|:--:|
| Phase 1 | 仓库 + 协议 + SQL | ✅ |
| Phase 2 | 握手 + 账户 | ✅ |
| Phase 3 | 大厅 | ✅ |
| Phase 4 | 对局 | ✅ |
| Phase 5 | AI 对战 | ✅ |
| Phase 6 | 商城 | ⬜ |
| Phase 7 | 测试验收 | ⬜ |
| Phase 8 | 部署上线 | ⬜ |

---

## 📄 License

MIT License · Copyright (c) 2026 rsznbnjj
