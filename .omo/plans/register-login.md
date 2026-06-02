# Register/Login Implementation Plan

## Overview
实现五子棋对战平台的客户端和服务端注册/登录功能。服务端已有完整网络层、握手、UserDao、MysqlPool、RedisPool。需补充 proto、PasswordHasher、RateLimiter、SessionManager、AccountHandler。

## Current State
- ✅ Client: ProtocolCodec, NetworkManager, CryptoSession, HandshakeCrypto, SessionCipher
- ✅ Server: UserDao (完整), MysqlPool, RedisPool, HandshakeHandler, Crypto, 网络模块
- ❌ Proto 文件不存在
- ❌ PasswordHasher / RateLimiter / SessionManager / AccountHandler 不存在
- ❌ 客户端无 UserModel / LoginWidget / LoginController

## TODOs

- [ ] 1. 创建 `proto/gomoku.proto` + 编译 C++ 代码（本地 Windows + 推送远程 Linux）
- [ ] 2. 服务端：实现 PasswordHasher + RateLimiter + SessionManager + AccountHandler 并编译
- [ ] 3. 客户端：集成 protobuf + 创建 UserModel + 扩展 NetworkManager auth 命令
- [ ] 4. 客户端：创建 LoginWidget + LoginController（登录/注册表单）
- [ ] 5. 编译验证：客户端编译通过，服务端编译通过

## Final Verification Wave
- [ ] F1. Oracle 审查协议设计
- [ ] F2. Oracle 审查安全实现
- [ ] F3. 代码质量审查
- [ ] F4. 端到端验证

## Acceptance Criteria
- Proto 可编译，登录响应包含 sessionId
- 密码落库仅存 BCrypt 哈希
- 登录失败限流覆盖 IP/用户名/用户名+IP
- 客户端编译通过
- 服务端编译通过
