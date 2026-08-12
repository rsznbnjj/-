# Draft: 大厅模块开发规划

## Requirements (confirmed from HTML mockup + docs)
- 大厅三栏布局：左（排行榜+在线玩家）、中（房间列表+操作按钮）、右（聊天+好友）
- 苹果毛玻璃风格，frameless 窗口，圆角+阴影
- 房间列表表格：房间号、人数、是否加密、房间状态
- 底部功能按钮：创建房间、加入房间、AI对战、商城、战绩
- 排行榜（前三+展开按钮）、在线玩家列表、大厅聊天、好友列表

## Technical Decisions
- 客户端：Qt 5.15.2 C++11，QMainWindow frameless，QSS 样式
- 服务端：C++11 Linux，epoll reactor
- 通信：JSON over AES-GCM（握手后）
- 协议：CMD_ROOM_LIST(2001), CMD_ROOM_LIST_UPDATE_NOTIFY(2002), CMD_ONLINE_COUNT_NOTIFY(2003), CMD_LOBBY_CHAT(2004), CMD_LOBBY_CHAT_NOTIFY(2005), CMD_RANK_LIST(2007)
- Redis：room:list(Hash), room:list:version(String), rank:rating(ZSet), online:count(String)

## Research Findings
- [protocol]: 命令码 2000-2999 为大厅/聊天/排行榜段
- [client-pattern]: GameMainWindow 已有 frameless+QSS+NetworkManager 信号模式
- [server]: 远程 192.168.84.129，需 SSH 操作
- [codebase]: 客户端无独立 Model 层，状态管理在 Widget 内，可沿用此模式

## User Decisions (confirmed)
- 好友列表：✅ 完整实现好友系统 — 双向确认模型、服务端主动推送、上限 100 人
- 底部按钮：✅ 仅 UI 占位（点击 toast "功能开发中，敬请期待"）
- 窗口架构：✅ 新建独立 LobbyWindow（QMainWindow），登录后 LobbyWindow 显示
- 聊天持久化：✅ 仅实时广播（服务端内存缓存最近 200 条）
- 排行榜展开：✅ 面板内联扩展（非弹窗）
- 好友关系：✅ 双向确认（A申请→B接受→互为好友，删除双向解除）
- 好友上限：✅ 100 人/用户
- 好友状态：✅ 服务端主动推送 CMD_FRIEND_STATUS_NOTIFY

## Design Decisions (resolved by exploration)
- 房间列表分页：按文档 page/pageSize 实现，默认 20 条/页
- 在线玩家：HTML 显示玩家名称列表，需新增 CMD_ONLINE_PLAYERS 协议（文档仅定义 COUNT）
- QSS 风格：沿用 GameMainWindow 的苹果毛玻璃 + frameless 模式
- 聊天历史：新进大厅玩家拉取最近 200 条缓存消息

## Remaining Ambiguity
- 在线玩家列表协议未定义——HTML 原型显示玩家名称列表，但文档仅有 CMD_ONLINE_COUNT_NOTIFY(2003)。需新增协议设计。
- LobbyWindow 的关闭行为——关闭大厅窗口是否等于登出？

## Scope Boundaries
- INCLUDE: LobbyWindow（三栏大厅界面）、RoomListWidget、ChatWidget、RankPreviewWidget、OnlinePlayersWidget、FriendListWidget
- INCLUDE: 服务端 LobbyHandler（CMD_ROOM_LIST、CMD_ONLINE_COUNT_NOTIFY、CMD_ONLINE_PLAYERS、RoomListUpdateNotify）
- INCLUDE: 服务端 ChatHandler（CMD_LOBBY_CHAT、CMD_LOBBY_CHAT_NOTIFY）+ 内存缓存 200 条
- INCLUDE: 服务端 RankHandler（CMD_RANK_LIST、排行榜定时刷新 5min）
- INCLUDE: 服务端 FriendHandler（好友CRUD + 状态推送，全部新协议：CMD_FRIEND_ADD/ACCEPT/DELETE/LIST/STATUS_NOTIFY）
- INCLUDE: 底部按钮 UI 占位（toast 提示）
- INCLUDE: LoginWidget → LobbyWindow 导航流程
- INCLUDE: 好友系统 MySQL 表 + Redis 缓存设计
- EXCLUDE: 加入房间/创建房间功能（Phase 4 房间模块）
- EXCLUDE: AI对战/商城/战绩页面实现（Phase 5/6）
- EXCLUDE: 好友聊天（仅大厅聊天，私聊留待后续）
