# Gomoku Online — 项目文件位置导航

> 五子棋网络对战平台（C/S 架构）
> 最后更新：2026-06-02

---

## 项目根目录

| 文件 | 说明 |
|------|------|
| `CMakeLists.txt` | 根 CMake 构建文件。`BUILD_CLIENT` / `BUILD_SERVER` 开关 |
| `AGENTS.md` | 项目概要、文档索引、开发约束、编码前必读 |
| `.gitignore` | Git 忽略规则 |
| `test_connection.cpp` | 原始 TCP 握手协议测试工具（`ws2_32`） |

---

## 服务端 — 远程 Linux（192.168.84.129: /opt/project）

| 路径 | 说明 |
|------|------|
| **构建** | |
| `CMakeLists.txt` | 根 CMake |
| `server/CMakeLists.txt` | 服务端 CMake（6 个静态库 + 1 个可执行文件 + 4 个测试） |
| **入口** | |
| `server/src/main.cpp` | 服务端入口：加载配置、ECDSA 密钥、数据库、HandshakeHandler、TcpServer |
| **网络层** (`server/src/network/`) | |
| `ProtocolCodec.{h,cpp}` | 13 字节包头编解码（magic=0xABCD, version=0x01） |
| `Connection.{h,cpp}` | 连接对象：状态机、seqNum、sendQueue、auth 元数据 |
| `Acceptor.{h,cpp}` | 非阻塞 `accept4` 封装 |
| `EpollManager.{h,cpp}` | epoll ET 封装 |
| `LogicThreadPool.{h,cpp}` | 固定大小逻辑线程池 |
| `TcpServer.{h,cpp}` | 多线程 Reactor：多 IO epoll + 逻辑线程池 |
| **加密层** (`server/src/crypto/`) | |
| `CryptoSession.{h,cpp}` | ECDH P-256 密钥对生成 / 共享密钥计算 |
| `SessionCipher.{h,cpp}` | AES-256-GCM 加解密（cmdId+seqNum+length 为 AAD） |
| `HandshakeCrypto.{h,cpp}` | HKDF-SHA256、HMAC 握手证明、ECDSA 签名/验证、指纹计算 |
| **业务层** (`server/src/handler/`) | |
| `HandshakeHandler.{h,cpp}` | ClientHello→ServerHello→HandshakeFinish 握手流程 |
| `AccountHandler.{h,cpp}` | 注册(1001)/登录(1002)/登出(1007)/验证码(1006)/重置密码(1005)/修改密码(1004) |
| **数据层** (`server/src/db/`) | |
| `MysqlPool.{h,cpp}` | MySQL 连接池 |
| `RedisPool.{h,cpp}` | Redis 连接池（含 RedisGuard RAII 封装） |
| `UserDao.{h,cpp}` | 用户 CRUD：create/find/findByEmail/findByUid/updatePassword/updateStreak/deductCoin/addCoin/addDailyCoin/updateGameStats |
| `RoomDao.{h,cpp}` | 房间 CRUD |
| `GameRecordDao.{h,cpp}` | 对局记录 CRUD |
| `ShopDao.{h,cpp}` | 商城 |
| `SecurityAuditLogger.{h,cpp}` | 安全审计日志记录 |
| **工具层** (`server/src/common/`) | |
| `Config.{h,cpp}` | JSON 配置加载，环境变量读取密码 |
| `Logger.{h,cpp}` | spdlog 日志封装 |
| **配置与 SQL** | |
| `server/config/server.example.conf` | 服务端配置模板 |
| `server/config/server.json` | 实际运行配置 |
| `server/sql/schema.sql` | 建表脚本（7 表：users/rooms/game_records/shop_items/user_items/coin_logs/security_audit_logs） |
| **测试** (`server/test/`) | |
| `test_logger.cpp` | 日志模块测试 |
| `test_config.cpp` | 配置模块测试 |
| `test_network.cpp` | 网络模块 17 个测试用例 |
| `test_crypto.cpp` | 加密模块测试 |

---

## 客户端 — Windows 本地（D:\AI项目）

### 客户端库 (`client/`)

| 路径 | 说明 |
|------|------|
| **网络层** (`client/src/network/`) | |
| `ProtocolCodec.{h,cpp}` | 客户端 13 字节包头编解码 |
| `NetworkManager.{h,cpp}` | Qt QObject 网络管理器：TCP 连接、ECDH 握手、AES-GCM 加解密、心跳(15s)、seqNum、自动重连 |
| **加密层** (`client/src/crypto/`) | |
| `CryptoSession.{h,cpp}` | ECDH P-256（客户端实现） |
| `SessionCipher.{h,cpp}` | AES-256-GCM（客户端实现） |
| `HandshakeCrypto.{h,cpp}` | HKDF、HMAC 握手证明、ECDSA 签名验证、指纹计算（客户端实现） |
| **测试** (`client/tests/`) | |
| `test_protocol_codec.cpp` | 协议编解码测试 |
| `test_network_manager.cpp` | NetworkManager 单元测试 |
| `test_crypto.cpp` | 加密模块测试 |
| `test_handshake_protocol.cpp` | 握手协议测试 |
| `test_nm_live.cpp` | NetworkManager 实时连接测试 |
| `test_account_e2e.cpp` | 账户端到端测试 |
| `test_login_only.cpp` | 仅登录测试 |
| `test_qtapp.cpp` | Qt 应用基础测试 |

### 客户端 GUI (`gomoku_client_gui/`)

| 文件 | 说明 |
|------|------|
| `main.cpp` | 应用入口：创建 LoginWidget → 登录成功→GameMainWindow |
| `LoginWidget.{h,cpp}` | 登录界面：frameless、QSS 样式、验证码 toast、自动重连 |
| `RegisterWidget.{h,cpp}` | 注册界面：独立窗口、完整表单验证 |
| `ForgotPwdWidget.{h,cpp}` | 找回密码界面：独立窗口、email+code+newPassword |
| `GameMainWindow.{h,cpp}` | 游戏主窗口：用户信息、修改密码、登出、日志面板 |
| `ChangePasswordDialog.{h,cpp}` | 修改密码对话框：旧密码+新密码+session 校验 |

---

## 协议定义 (`proto/`)

| 文件 | 说明 |
|------|------|
| `gomoku_defs.h` | 共享 C++ 头文件：命令码枚举 + 错误码枚举（客户端/服务端共用） |
| `gomoku.proto` | Protobuf 3 定义（保留以备将来迁移） |

---

## 设计文档 (`第二版/`)

### 项目级

| 文件 | 说明 |
|------|------|
| `project/00_项目概述.md` | 架构总览、分层职责、全局约束 |
| `project/21_开发任务拆解.md` | 8 个 Phase 拆解、完成状态跟踪 |
| `project/schema.sql` | 数据库建表脚本（与 server/sql/schema.sql 一致） |

### 服务端

| 文件 | 说明 |
|------|------|
| `server/02_账号安全模块.md` | ECDH/ECDSA 握手、AES-GCM 加密、session 管理、限流 |
| `server/04_房间匹配模块.md` | 创建/加入/随机匹配/离开/准备（设计中） |
| `server/05_对局系统模块.md` | 落子/胜负/悔棋/和棋/认输（设计中） |
| `server/08_聊天社交模块.md` | 大厅聊天/房间聊天（设计中） |
| `server/09_排行榜系统模块.md` | 积分榜/连胜榜/胜率榜（设计中） |
| `server/10_商城系统模块.md` | 道具/购买/装备/金币流水（设计中） |
| `server/11_数据库管理模块.md` | MySQL 池、DAO 建议、schema 说明 |
| `server/12_Redis缓存模块.md` | Key 设计、一致性策略 |
| `server/13_网络通信模块.md` | 包格式、连接对象、收发包流程、seqNum 规则 |
| `server/15_服务端Reactor模块.md` | Reactor 模型设计 |

### 客户端

| 文件 | 说明 |
|------|------|
| `client/16_Qt客户端架构模块.md` | Qt 架构、NetworkManager、界面列表 |
| `client/03_游戏大厅模块.md` | 房间列表、在线人数、聊天（设计中） |
| `client/07_离线AI模块.md` | 本地 AI 设计（未实现） |

### 共享

| 文件 | 说明 |
|------|------|
| `shared/01_用户系统模块.md` | 注册/登录/密码重置流程、格式规则 |
| `shared/06_计时与断线重连模块.md` | 步时/局时/心跳/断线重连策略 |
| `shared/14_通信协议模块.md` | 包格式、命令码、JSON 消息格式、调用示例 |
| `shared/20_错误码与接口索引.md` | 完整错误码表、命令索引 |

### 运维

| 文件 | 说明 |
|------|------|
| `ops/17_配置管理模块.md` | 服务端/客户端配置格式与安全要求 |
| `ops/18_日志监控部署模块.md` | 日志分类、监控指标、systemd 部署 |
| `ops/19_测试验收模块.md` | 测试分层、用例清单、验收门槛 |

---

## 接口文档 (`api/`)

| 文件 | 说明 |
|------|------|
| `README.md` | 概述、文档索引、快速开始、协议速览 |
| **共享** | |
| `shared/protocol.md` | 包格式、命令码、错误码、seqNum 规则 |
| **服务端** | |
| `server/network.md` | TcpServer/Connection/HandshakeHandler 配置与调用示例 |
| `server/account.md` | 账户 6 个命令的 JSON 请求/响应格式与错误码 |
| **客户端** | |
| `client/network.md` | NetworkManager 状态机、信号、收发流程 |
| `client/crypto.md` | CryptoSession/SessionCipher/HandshakeCrypto 完整 API |
| `client/protocol_codec.md` | ProtocolCodec 编解码 |
| `client/gui.md` | 5 个 GUI 组件的构造、信号、网络交互 |

---

## 工作流 (`omo/`)

| 路径 | 说明 |
|------|------|
| `.omo/AccountHandler.{h,cpp}` | 服务端 AccountHandler 副本（工作流参考） |
| `.omo/notepads/` | 工作流笔记 |
| `.omo/plans/` | 工作流计划 |
| `.omo/run-continuation/` | 运行延续会话 |

---

## 构建输出 (`build_client/`)

> 由 CMake 生成，不纳入版本管理。包含 MSVC 编译的客户端二进制和测试程序。

---

## 关键技术索引

| 技术 | 位置 |
|------|------|
| 握手协议 | `server/src/handler/HandshakeHandler.cpp` / `gomoku_client_gui/.../NetworkManager.cpp` |
| 加密实现 | `server/src/crypto/` / `client/src/crypto/` |
| 账户业务 | `server/src/handler/AccountHandler.cpp` |
| 包格式 | `server/src/network/ProtocolCodec.cpp` / `client/src/network/ProtocolCodec.cpp` |
| 数据库 | `server/sql/schema.sql` / `server/src/db/` |
| 客户端 UI | `gomoku_client_gui/` |
| 连接配置 | `192.168.84.129:9527`（`gomoku_client_gui/LoginWidget.cpp`） |
| 服务端指纹 | `SHA256:9c454523bb13e9fdb164ddb7388164a8a58a94a3ec014f2274f63f25c27c927d` |
