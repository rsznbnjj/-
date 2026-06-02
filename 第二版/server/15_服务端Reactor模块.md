# 15 服务端Reactor模块

## 模块定位

服务端 Reactor 模块提供高并发网络底座：accept、epoll、非阻塞 IO、线程池和任务投递。

## 线程模型

```mermaid
flowchart TD
    Main["Main Thread"] --> Acceptor["Acceptor"]
    Acceptor --> IO["I/O Threads x4"]
    IO --> Decode["解密/解码"]
    Decode --> Logic["LogicThreadPool x8"]
    Logic --> DB["MySQLPool x16"]
    Logic --> Redis["RedisPool x8"]
    Logic --> Send["响应按 Connection 所属 IO 线程回投"]
```

## 组件

| 组件 | 职责 |
|---|---|
| `TcpServer` | 生命周期、监听端口 |
| `EpollManager` | epoll fd、事件注册和分发 |
| `Acceptor` | accept 新连接 |
| `Connection` | 单连接状态 |
| `ProtocolCodec` | Header 编解码 |
| `LogicThreadPool` | 业务任务队列 |
| `TimerScheduler` | 心跳、计时、定时任务 |

## 并发设计

- `Connection` 的 `sendQueue` 必须只由所属 IO 线程消费。
- 业务线程不得直接并发写 `sendQueue`，必须：
  - 通过 `Connection` 级互斥锁保护，或
  - 通过无锁队列 + 事件唤醒所属 IO 线程，或
  - 采用按 `Connection` 固定归属的 IO 线程串行回投。
- 同一 `GameSession` 的业务消息必须串行处理，避免跨逻辑线程竞争。

## 实现要点

- fd 全部设置非阻塞。
- epoll 使用 ET 模式时必须循环读到 `EAGAIN`。
- 发送队列为空后取消 `EPOLLOUT`。
- 业务线程不能直接阻塞网络线程。
- 连接关闭必须清理 Redis 在线状态和房间引用。
- 握手失败、重放包、GCM 校验失败都必须进入统一安全关闭路径。

## 验收标准

- 10000+ 空闲长连接稳定 30 分钟。
- 1000 QPS 登录/大厅请求不崩溃。
- 多逻辑线程并发回包时无 `sendQueue` 数据竞争。
- 业务线程阻塞时网络线程仍可接受新连接。
- SIGTERM 可优雅退出。
