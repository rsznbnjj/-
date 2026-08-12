# Draft: 大厅功能完善

## Requirements (confirmed)
- 完善 3 个推送功能：ROOM_LIST_UPDATE_NOTIFY、ONLINE_COUNT_NOTIFY、排行榜真实数据
- 排行榜用 Redis Sorted Set 缓存
- LobbyWidget 挂载到 GameMainWindow 作为登录后默认页面
- 房间创建/加入留到 Phase 4
- TDD 测试策略

## Technical Decisions
- 房间变化推送：任何房间增删改 → 递增 room:list:version → broadcast ROOM_LIST_UPDATE_NOTIFY(delta, version)
- 在线人数：TcpServer 维护 authed 连接计数，变化阈值 1% 或 10 秒兜底，分批广播
- 排行榜：MySQL users 表 ORDER BY rating DESC → 缓存到 Redis ZADD rank:rating，有更新时刷新

## Scope Boundaries
- INCLUDE: CMD_ROOM_LIST_UPDATE_NOTIFY 推送, CMD_ONLINE_COUNT_NOTIFY 广播, CMD_RANK_LIST 真实数据, GameMainWindow 集成 LobbyWidget
- EXCLUDE: 房间创建/加入/删除, 对局, 商城, AI
