# 服务端账户模块 API

## 概述

账户模块提供注册、登录、发送验证码、重置密码、修改密码和退出登录功能。所有请求使用 JSON 格式，响应包含 `code` 和 `message` 字段。

通用响应格式：
```json
// 成功
{"code": 0, "message": "ok"}

// 失败
{"code": 1001, "message": "Username already exists"}
```

## 接口说明

### CMD_REGISTER (1001) — 注册

**请求：**
```json
{
  "username": "player01",
  "password": "Pass1234",
  "email": "player01@example.com",
  "code": "2847"
}
```
- `username`: 4-16 位，字母开头，仅允许字母、数字、下划线
- `password`: 8-32 位，至少 1 个字母 + 1 个数字
- `email`: 邮箱地址（先通过 CMD_SEND_VERIFY_CODE 获取验证码）
- `code`: 验证码

**成功响应 (code=0)：**
```json
{
  "code": 0,
  "message": "ok",
  "uid": 10001,
  "username": "player01"
}
```

**失败响应：**
| code | message | 说明 |
|------|---------|------|
| 1004 | "Username must be 4-16 characters" | 用户名格式 |
| 1003 | "Password must be 8-32 characters" | 密码格式 |
| 1009 | "Too many registrations from this IP" | IP 限流 |
| 1007 | "Verification code expired or not requested" | 验证码错误/过期 |
| 1001 | "Username already exists" | 用户名已存在 |

**限制：** 每 IP 每小时最多 100 次注册

---

### CMD_LOGIN (1002) — 登录

**请求：**
```json
{
  "username": "player01",
  "password": "Pass1234"
}
```

**可选字段：**
```json
{
  "username": "player01",
  "password": "Pass1234",
  "code": "2847"
}
```
- `code`: 可选验证码，用于二次验证

**成功响应 (code=0)：**
```json
{
  "code": 0,
  "message": "ok",
  "sessionId": "a1b2c3d4e5f6...64hexchars",
  "sessionExpireAt": 1710000000,
  "userInfo": {
    "uid": 10001,
    "username": "player01",
    "nickname": "",
    "coins": 0,
    "diamonds": 0,
    "wins": 0,
    "losses": 0,
    "draws": 0,
    "rating": 1000
  }
}
```

**失败响应：**
| code | message | 说明 |
|------|---------|------|
| 1002 | "Invalid username or password" | 用户名或密码错误 |
| 1010 | "Too many login attempts..." | IP 或用户维度限流 |
| 1007 | "Verification code..." | 验证码错误（如有提供） |

**限制：** 每 IP 5分钟最多 10 次；每用户 5分钟最多 5 次；每用户+IP 组合 5分钟最多 5 次

---

### CMD_SEND_VERIFY_CODE (1006) — 发送验证码

**请求：**
```json
{
  "email": "player01@example.com"
}
```

**成功响应：**
```json
{
  "code": 0,
  "message": "Verification code generated",
  "verifyCode": "2847"
}
```
> 注意：验证码在响应中明文返回（开发阶段），生产环境应通过邮件/短信发送。

**限制：** 每邮箱 60 秒 1 次；每 IP 每小时最多 10 次

---

### CMD_RESET_PASSWORD (1005) — 重置密码

**请求：**
```json
{
  "email": "player01@example.com",
  "code": "2847",
  "newPassword": "NewPass5678"
}
```
- 先通过 CMD_SEND_VERIFY_CODE 获取验证码
- `newPassword`: 8-32 位，至少 1 个字母 + 1 个数字

**成功响应：** `{"code": 0, "message": "ok"}`

**成功后：** 该用户所有旧 session 失效，需重新登录。

---

### CMD_CHANGE_PASSWORD (1004) — 修改密码

需要登录（携带 sessionId）。

**请求：**
```json
{
  "sessionId": "a1b2c3d4...",
  "oldPassword": "OldPass1234",
  "newPassword": "NewPass5678"
}
```

**成功响应：** `{"code": 0, "message": "ok"}`

**失败：**
| code | message | 说明 |
|------|---------|------|
| 1005 | "Session invalid or expired..." | session 过期 |
| 1011 | "Old password incorrect" | 旧密码错误 |

---

### CMD_LOGOUT (1007) — 退出登录

**请求：**
```json
{
  "sessionId": "a1b2c3d4..."
}
```

**成功响应：** `{"code": 0, "message": "ok"}`

**副作用：** 服务端删除 Redis 中的 session 和相关元数据。

## 内部 API

### AccountHandler 方法

| 方法 | 命令 | 说明 |
|------|------|------|
| `handleRegister(conn, jsonBody, clientIp)` | 1001 | 注册 |
| `handleLogin(conn, jsonBody, clientIp)` | 1002 | 登录 |
| `handleLogout(conn, jsonBody)` | 1007 | 退出 |
| `handleSendVerifyCode(jsonBody, clientIp)` | 1006 | 发送验证码 |
| `handleResetPassword(jsonBody, clientIp)` | 1005 | 重置密码 |
| `handleChangePassword(jsonBody, clientIp)` | 1004 | 修改密码 |

### 密码规则

- 哈希算法：BCrypt (cost=12)，通过 `crypt()` 系统调用
- 不存储明文密码
- 密码验证使用 `strcmp(result, hash) == 0`

### Session 管理

- 存储：Redis `session:{sessionId}` → `uid`（TTL=86400秒 / 24小时）
- 元数据：Redis `session_meta:{sessionId}` Hash
- 用户会话集：Redis `user:{uid}:sessions` Set
- sessionId：64 字符 hex 字符串（32 字节随机数）

### 限流器

基于 Redis `INCR` + `EXPIRE`：
- Key 格式：`rate:{key}`（实际代码使用 `login:ip:{clientIp}` 等前缀）
- 第一次 INCR 后设置 EXPIRE
- 计数超过阈值返回错误
- Redis 不可用时"放行"（fail open，记录警告日志）

### 调用示例

使用 curl 调试（模拟客户端，需先绕过加密）：

```bash
# 1. 注册
curl -X POST -d '{"username":"test01","password":"Test1234","email":"test01@gomoku.local","code":"1234"}' \
  http://192.168.84.129:9527/register

# 2. 登录
curl -X POST -d '{"username":"test01","password":"Test1234"}' \
  http://192.168.84.129:9527/login
```
> 注：C/S 架构下是 TCP 直连，无 HTTP 端点。以上仅为示意。
