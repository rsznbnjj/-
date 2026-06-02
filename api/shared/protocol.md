# 通信协议基础 & 命令码索引

## 包格式

所有通信使用 13 字节固定长度包头 + 变长 Body。

```
Header (13 bytes):
  Offset  Size  字段      说明
  0       2     magic    固定 0xABCD（大端）
  2       1     version  协议版本 0x01
  3       4     length   Body 长度（大端，最大 1048576）
  7       2     cmdId    命令号（大端）
  9       4     seqNum   序列号（大端）

Body:
  握手前：明文 JSON 数据
  握手后：IV(12) + AES-256-GCM 密文 + Tag(16)
```

## 握手流程

1. **Client → Server**: `CMD_CLIENT_HELLO (9001)`
   - Body: `keyLen(2) + ECDH公钥(keyLen字节) + Nonce(16字节)`
2. **Server → Client**: `CMD_SERVER_HELLO (9002)`
   - Body: `ephKeyLen(2) + 临时公钥 + servKeyLen(2) + 长期公钥 + sigLen(2) + ECDSA签名 + Nonce(16)`
3. **Client → Server**: `CMD_HANDSHAKE_FINISH (9003)`
   - Body: `proof(32字节)` — HMAC-SHA256 握手证明

握手完成后启用 AES-256-GCM 加密。AAD = `cmdId + seqNum + length`。

## 命令码索引

定义在 `proto/gomoku_defs.h`：

### 通用 / 握手 / 心跳 (9000-9099)

| 命令 | 值 | 方向 | 说明 |
|------|----|------|------|
| `CMD_HEARTBEAT` | 0 | C↔S | 心跳（cmdId=0，空 Body） |
| `CMD_CLIENT_HELLO` | 9001 | C→S | 握手第一步 |
| `CMD_SERVER_HELLO` | 9002 | S→C | 握手第二步 |
| `CMD_HANDSHAKE_FINISH` | 9003 | C→S | 握手完成证明 |
| `CMD_HEARTBEAT_ACK` | 9004 | S→C | 心跳回复 |
| `CMD_TIME_SYNC_NOTIFY` | 9005 | S→C | 时间同步通知 |
| `CMD_TIME_OUT_NOTIFY` | 9006 | S→C | 超时通知 |

### 账户系统 (1000-1999)

| 命令 | 值 | 方向 | 说明 |
|------|----|------|------|
| `CMD_REGISTER` | 1001 | C→S | 注册 |
| `CMD_LOGIN` | 1002 | C→S | 登录 |
| `CMD_CHANGE_PASSWORD` | 1004 | C→S | 修改密码 |
| `CMD_RESET_PASSWORD` | 1005 | C→S | 重置密码 |
| `CMD_SEND_VERIFY_CODE` | 1006 | C→S | 发送验证码 |
| `CMD_LOGOUT` | 1007 | C→S | 退出登录 |

### 游戏大厅 (2000-2999)

| 命令 | 值 | 方向 | 说明 |
|------|----|------|------|
| `CMD_ROOM_LIST` | 2001 | C→S | 拉取房间列表 |
| `CMD_ROOM_LIST_UPDATE_NOTIFY` | 2002 | S→C | 房间变更增量推送 |
| `CMD_ONLINE_COUNT_NOTIFY` | 2003 | S→C | 在线人数推送 |
| `CMD_LOBBY_CHAT` | 2004 | C→S | 大厅聊天 |
| `CMD_LOBBY_CHAT_NOTIFY` | 2005 | S→C | 大厅聊天广播 |
| `CMD_ROOM_CHAT` | 2006 | C→S | 房间聊天 |
| `CMD_RANK_LIST` | 2007 | C→S | 拉取排行榜 |

### 房间 / 对局 (3000-3999)

| 命令 | 值 | 方向 | 说明 |
|------|----|------|------|
| `CMD_CREATE_ROOM` | 3001 | C→S | 创建房间 |
| `CMD_JOIN_ROOM` | 3002 | C→S | 加入房间 |
| `CMD_RANDOM_JOIN` | 3003 | C→S | 随机加入 |
| `CMD_LEAVE_ROOM` | 3004 | C→S | 离开房间 |
| `CMD_READY` | 3005 | C→S | 准备 |
| `CMD_READY_NOTIFY` | 3006 | S→C | 准备状态通知 |
| `CMD_GAME_START_NOTIFY` | 3007 | S→C | 对局开始通知 |
| `CMD_PLACE_STONE` | 3008 | C→S | 落子 |
| `CMD_PLACE_STONE_NOTIFY` | 3009 | S→C | 落子广播 |
| `CMD_UNDO_REQUEST` | 3010 | C→S | 悔棋请求 |
| `CMD_UNDO_RESPONSE` | 3011 | C→S | 悔棋回复 |
| `CMD_UNDO_NOTIFY` | 3012 | S→C | 悔棋结果广播 |
| `CMD_DRAW_REQUEST` | 3013 | C→S | 和棋请求 |
| `CMD_DRAW_RESPONSE` | 3014 | C→S | 和棋回复 |
| `CMD_SURRENDER` | 3015 | C→S | 认输 |
| `CMD_GAME_OVER_NOTIFY` | 3016 | S→C | 对局结束通知 |

### 商城 (4000-4999)

| 命令 | 值 | 方向 | 说明 |
|------|----|------|------|
| `CMD_SHOP_LIST` | 4001 | C→S | 商品列表 |
| `CMD_BUY_ITEM` | 4002 | C→S | 购买道具 |
| `CMD_USE_ITEM` | 4003 | C→S | 使用/装备道具 |

## 错误码

| 错误码 | 常量 | 说明 |
|--------|------|------|
| 0 | `ERR_SUCCESS` | 成功 |
| 1001 | `ERR_USERNAME_EXISTS` | 用户名已存在 |
| 1002 | `ERR_LOGIN_FAILED` | 用户名或密码错误 |
| 1003 | `ERR_PASSWORD_FORMAT` | 密码格式不符合要求 |
| 1004 | `ERR_USERNAME_FORMAT` | 用户名格式不符合要求 |
| 1005 | `ERR_SESSION_INVALID` | Session 无效或已过期 |
| 1006 | `ERR_EMAIL_REGISTERED` | 邮箱已注册 |
| 1007 | `ERR_VERIFY_CODE` | 验证码错误或已过期 |
| 1008 | `ERR_EMAIL_RATE_LIMIT` | 邮箱发送过于频繁 |
| 1009 | `ERR_IP_REGISTER_LIMIT` | IP 注册次数超限 |
| 1010 | `ERR_LOGIN_RATE_LIMIT` | 登录失败次数过多 |
| 1011 | `ERR_OLD_PASSWORD` | 旧密码错误 |
| 1012 | `ERR_SERVER_AUTH_FAILED` | 服务端身份验证失败 |
| 1013 | `ERR_REPLAY_DETECTED` | 检测到重放请求 |
| 1014 | `ERR_DEVICE_MISMATCH` | 设备指纹不匹配 |
| 2001 | `ERR_ROOM_NOT_FOUND` | 房间不存在 |
| 2002 | `ERR_ROOM_FULL` | 房间已满 |
| 2003 | `ERR_ROOM_PASSWORD` | 房间密码错误 |
| 2004 | `ERR_ALREADY_IN_ROOM` | 已在其他房间中 |
| 2005 | `ERR_NOT_IN_ROOM` | 不在任何房间中 |
| 2006 | `ERR_NOT_YOUR_TURN` | 不是你的回合 |
| 2007 | `ERR_INVALID_MOVE` | 落子位置无效 |
| 2008 | `ERR_ROOM_IN_GAME` | 房间已在对局中 |
| 2009 | `ERR_UNDO_LIMIT` | 悔棋次数已用完 |
| 2010 | `ERR_PENDING_REQUEST` | 对方已提出悔棋/和棋，请先处理 |
| 2011 | `ERR_ROOM_VERSION` | 房间状态版本过期 |
| 3001 | `ERR_INSUFFICIENT_COINS` | 金币不足 |
| 3002 | `ERR_INSUFFICIENT_DIAMONDS` | 钻石不足 |
| 3003 | `ERR_ITEM_OWNED` | 道具已拥有 |
| 3004 | `ERR_ITEM_NOT_FOUND` | 道具不存在 |
| 3005 | `ERR_DAILY_LIMIT` | 每日金币上限已达上限 |
| 9999 | `ERR_INTERNAL` | 服务器内部错误 |

## seqNum 规则

- 类型 `uint32`，单连接单调递增。
- 服务端维护 `maxAcceptedSeqNum`，只接受 `(int32_t)(seqNum - maxAcceptedSeqNum) > 0` 的包。
- 使用有符号比较处理回绕问题。
- 发包使用 `nextSendSeqNum`，每次发送后自增。初始值为 1。
