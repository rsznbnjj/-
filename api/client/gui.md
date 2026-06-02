# 客户端 GUI 模块 API

## 概述

Qt 5.15.2 GUI 组件，提供登录、注册、找回密码、游戏大厅和修改密码功能。所有界面使用 QSS 样式，支持现代扁平化设计。

**源码目录：** `gomoku_client_gui/`

## LoginWidget

**文件：** `LoginWidget.{h,cpp}`
**类型：** `QWidget`（无边框，可拖动）

登录界面，包含：
- 标题 "五子棋"
- 状态标签（连接状态）
- 用户名输入框
- 密码输入框（`Password` 模式）
- 验证码输入框 + 获取验证码按钮
- 登录按钮
- 注册账号按钮
- 忘记密码按钮

### 公开方法

| 方法 | 说明 |
|------|------|
| `instance()` | 静态单例 |
| `loggedUsername()` | 静态，已登录用户名 |
| `network()` | 获取 NetworkManager 指针 |
| `resetForReconnect()` | 重置界面并重连 |

### 网络回调

| 信号处理 | 触发条件 | 界面变化 |
|----------|----------|----------|
| `onConnected()` | TCP 连接建立 | 状态: "正在加密握手..."，橙色 |
| `onHandshakeDone()` | 加密握手完成 | 状态: "已连接"，启用所有控件 |
| `onDisconnected()` | 连接断开 | 状态: "连接断开，2秒后重连"，红色，禁用控件，2秒后自动重连 |
| `onNetworkError(err)` | 网络错误 | 状态: "网络错误: ..."，红色 |

### 发送登录请求

```cpp
QJsonObject req;
req["username"] = username;
req["password"] = password;
// 可选验证码
req["code"] = code;
QByteArray json = QJsonDocument(req).toJson(QJsonDocument::Compact);
network_->sendPacket(1002, std::vector<uint8_t>(json.begin(), json.end()));
```

### 登录成功后的流程（main.cpp）

```cpp
// 连接到 packetReceived 信号，过滤 cmdId=1002
// 如果 code==0:
//   创建 GameMainWindow，传入 NetworkManager
//   设置用户信息（用户名、等级、金币）
//   隐藏 LoginWidget，显示 GameMainWindow
//   连接 GameMainWindow::logoutRequested:
//     → reparent NetworkManager 回 LoginWidget
//     → resetForReconnect()
//     → 显示 LoginWidget，删除 GameMainWindow
```

## RegisterWidget

**文件：** `RegisterWidget.{h,cpp}`
**类型：** `QWidget`（独立窗口，`Qt::Window` 标记）

注册界面，包含：
- 用户名输入（4-16位，字母开头）
- 邮箱输入
- 密码输入（8-32位，至少1字母+1数字）
- 确认密码
- 验证码输入 + 获取按钮
- 提交注册按钮
- 重置按钮

### Signals

| Signal | 说明 |
|--------|------|
| `registerSuccess(username)` | 注册成功后触发，LoginWidget 接收后自动填入用户名 |

### 本地验证

```cpp
// 用户名格式: /^[a-zA-Z][a-zA-Z0-9_]*$/
// 密码格式: 至少1字母 + 至少1数字
// 两次密码一致
// 验证码非空且匹配
```

### 发送注册请求

```cpp
QJsonObject req;
req["username"] = user;
req["password"] = pass;
req["email"] = email;
req["code"] = code;  // 验证码
network_->sendPacket(1001, std::vector<uint8_t>(j.begin(), j.end()));
```

## ForgotPwdWidget

**文件：** `ForgotPwdWidget.{h,cpp}`
**类型：** `QWidget`（独立窗口）

找回密码界面，包含：
- 邮箱输入
- 新密码输入（8-32位，至少1字母+1数字）
- 确认新密码
- 验证码输入 + 获取按钮
- 重置密码按钮

### 发送重置请求

```cpp
QJsonObject req;
req["email"] = email;
req["code"] = code;      // 验证码
req["newPassword"] = pass; // 新密码
network_->sendPacket(1005, std::vector<uint8_t>(j.begin(), j.end()));
```

## GameMainWindow

**文件：** `GameMainWindow.{h,cpp}`
**类型：** `QMainWindow`

登录后的主窗口，包含：
- 欢迎标语 + 用户信息
- 修改密码按钮
- 退出登录按钮
- 消息日志面板（`QTextEdit`，只读，Consolas 字体）

### 公开方法

| 方法 | 说明 |
|------|------|
| `setCurrentUser(username, userInfo, sessionId)` | 设置用户信息和 session |

### Signals

| Signal | 说明 |
|--------|------|
| `logoutRequested()` | 退出登录，main.cpp 中连接回 LoginWidget |

### 发送退出请求

```cpp
QJsonObject req;
req["sessionId"] = sessionId_;
network_->sendPacket(1007, std::vector<uint8_t>(j.begin(), j.end()));
emit logoutRequested();
```

## ChangePasswordDialog

**文件：** `ChangePasswordDialog.{h,cpp}`
**类型：** `QDialog`

修改密码对话框（登录状态下使用，无需验证码），包含：
- 当前密码输入
- 新密码输入
- 确认新密码
- 状态标签 + 确认修改按钮

### 发送修改密码请求

```cpp
QJsonObject req;
req["sessionId"] = sessionId_;
req["oldPassword"] = oldPass;
req["newPassword"] = newPass;
network_->sendPacket(1004, body);
```

### 响应处理

建议连接 `NetworkManager::packetReceived` 过滤 `cmdId==1004`：
- code==0: 显示成功提示，`accept()`
- 失败: 显示错误信息

## QSS 样式系统

所有界面使用统一的 QSS 样式：

| 颜色 | 用途 | 色值 |
|------|------|------|
| 背景色 | 窗口/卡片背景 | `#F7F9FA` |
| 主要色 | 登录按钮 / 链接 | `#1890FF` |
| 悬停色 | 按钮悬停 | `#40A9FF` |
| 禁用色 | 禁用按钮 | `#B0D4FF` |
| 输入框背景 | 未聚焦 | `#F2F3F5` |
| 输入框聚焦 | 聚焦时 | `#FFF` + `border: #1890FF` |
| 红色 | 错误 / 退出登录 | `#FF4D4F` |
| 绿色 | 验证码已收到 | `#52C41A` |

字体：`"Microsoft YaHei", "Segoe UI", sans-serif`

## 连接生命周期

```
LoginWidget 创建
  → new NetworkManager(parent=LoginWidget)
  → setServerFingerprint("SHA256:...")
  → connectToServer(192.168.84.129, 9527)
  → 握手完成 → 用户登录
  → GameMainWindow 接管 NetworkManager (reparent)
  → 退出登录 → NetworkManager 归还给 LoginWidget
  → LoginWidget.resetForReconnect() → 重连
```
