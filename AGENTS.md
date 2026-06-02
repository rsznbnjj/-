# AGENTS.md

## 项目概要

五子棋网络对战平台（C/S 架构）。`第二版/` 是按模块拆分的 23 份设计文档，目标工程结构见 `第二版/project/00_项目概述.md` 建议目录。

## 开发约束

- **客户端开发**：必须加载 `paste-client-dev` skill（Qt 5.15.2，Windows 本地开发）
- **服务端开发**：必须加载 `paste-server-dev` skill（C++11，Linux 远程服务器）
- **版本管理**：所有文档和代码必须通过 git 管理，遵循 Conventional Commits
- **编译验证**：每次开发后，服务端和客户端都必须编译主程序确认无编译错误（`make -j$(nproc) gomoku_server` / `cmake --build . --target gomoku_client`）

## 文档目录导航

| 目录 | 用途 | 先读 |
|------|------|------|
| `project/` | 项目概述、开发计划 | `00_项目概述.md` |
| `server/` | 服务端 11 份模块文档 | `README.md` |
| `client/` | 客户端 4 份模块文档 | `README.md` |
| `shared/` | 协议/错误码/公共规则 5 份 | `README.md` |
| `ops/` | 配置/部署/测试/安全验收 4 份 | `README.md` |

## 编码前必须修复的设计问题（审查报告 `审查报告.md`）

- R1: ECDSA 私钥保护方案缺失（加密存储+权限 600）
- R5: 房间状态机与对局状态机缺少联动定义
- R6: `confirmToken` 完全未定义
- R7: 金币每日上限缺少原子回滚方案

这些问题在 Phase 1 编码前必须完成设计修订。

## 推荐开发顺序

`project/21_开发任务拆解.md` 定义 8 个 Phase：
Phase 1 仓库+proto+SQL→Phase 2 握手+账户→Phase 3 大厅→Phase 4 对局→Phase 5 AI→Phase 6 商城→Phase 7 测试→Phase 8 部署

## Phase 1 前置依赖

- 完整 `gomoku.proto`（命令索引已补全）→ `shared/14_Protobuf协议模块.md`
- `schema.sql` 表冻结（rooms/game_records/coin_logs/security_audit_logs）
- 握手协议采用服务端签名认证（非裸 ECDH）
- `seqNum` 重放防护、`AuthContext.deviceFingerprint`、房间列表版本号已入协议
- 随机匹配、商城扣款、对局结算并发安全方案已确认

## 关键架构约束

- 握手必须含服务端 ECDSA 签名（防中间人）
- 所有业务包携带单连接递增 `seqNum` 作为 AES-GCM AAD
- 服务端只信任 `sessionId` 解析出的 `uid`
- 余额/结算/房间人数/对局状态写操作必须并发安全+幂等
- 房间密码不入 Redis 明文（SHA-256/BCrypt 哈希）
- `seqNum` uint32 回绕用有符号比较 `(int32_t)(seqNum - maxAcceptedSeqNum) > 0`

## Phase 3 完成 — 网络模块 (2026-05-27)

### 已创建

**gomoku_network** 静态库（`server/src/network/`），包含：

| 组件 | 职责 |
|------|------|
| `ProtocolCodec.{h,cpp}` | 13B 包头编码/解码 (magic=0xABCD, version=0x01, length/cmdId/seqNum 网络字节序)；`decodeHeader` 裸解码，`validateHeader` 校验魔法头/版本/长度上限 |
| `Connection.{h,cpp}` | 连接状态机 (Handshaking→Authed→InRoom→InGame→Closing)，`sendQueue` 线程安全互斥保护，`seqNum` 单向递增 + 有符号回绕比较，`recvBuffer` 粘包缓冲区，`updateActiveTime/isIdleFor` 空闲超时，auth 元数据 (uid/sessionId/sessionKey/roomId/deviceFingerprint) |
| `Acceptor.{h,cpp}` | 非阻塞 `accept4`，`SO_REUSEADDR`，绑定/监听/对端地址解析 |
| `EpollManager.{h,cpp}` | `epoll_create1` 封装，`addFd/modFd/delFd/wait`，边缘触发 |
| `LogicThreadPool.{h,cpp}` | 固定大小线程池 (默认 8)，`post` 投递任务，`condvar` 唤醒 |
| `TcpServer.{h,cpp}` | 多线程 Reactor 模型：多个 IO epoll 线程 + 逻辑线程池，边沿触发 accept → read → 粘包解析 → 投递逻辑线程，`sendPacket/disconnect` 外部 API，连接表互斥保护 |

**单元测试** (`test/test_network.cpp`): 17 个测试全部通过。
- ProtocolCodec: 编解码往返、空包体、部分包头、魔数错误、版本错误、超长包体、最大长度
- Connection: 初始状态、seqNum 递增/去重/回绕、发序号分配、发送队列、状态迁移、空闲超时、auth 字段、关闭

### CMakeLists.txt 更新
- 新增 `gomoku_network` 库目标 (链接 pthread)
- `gomoku_server` 链接 `gomoku_network`
- 新增 `test_network` 测试目标 + ctest 注册

### 网络模块架构
```
IO Thread (epoll ET)
  ├─ Acceptor::accept() → Connection → connections_ map
  ├─ handleRead: read→recvBuffer→parse packets→logicPool.post
  └─ handleWrite: popSend→write→EPOLLOUT mod

Logic Thread Pool
  └─ packetHandler_(conn, header, body)  ← 解密/业务分发点
```
