# 客户端 ProtocolCodec API

## 概述

`ProtocolCodec` 是客户端的协议编解码工具类，处理 13 字节固定长度包头的编码和解码。

**头文件：** `client/src/network/ProtocolCodec.h`
**所有方法均为静态。**

## 包格式

```cpp
#pragma pack(push, 1)
struct PacketHeader {
    uint16_t magic;    // 固定 0xABCD，网络字节序
    uint8_t  version;  // 固定 0x01
    uint32_t length;   // Body 长度，网络字节序
    uint16_t cmdId;    // 命令号，网络字节序
    uint32_t seqNum;   // 序列号，网络字节序
};
#pragma pack(pop)

static constexpr size_t HEADER_SIZE = sizeof(PacketHeader); // = 13
```

## 公开接口

| 方法 | 返回值 | 说明 |
|------|--------|------|
| `encode(cmdId, seqNum, body)` | `vector<uint8_t>` | 编码数据包（Header + Body） |
| `decodeHeader(data, len, header)` | `bool` | 解码 Header，成功返回 true |
| `validateHeader(header)` | `bool` | 校验 Header 合法性 |

### encode

```cpp
static std::vector<uint8_t> encode(uint16_t cmdId, uint32_t seqNum,
                                    const std::vector<uint8_t>& body);
```

- 所有多字节字段使用网络字节序（大端）
- 返回 `HEADER_SIZE + body.size()` 字节的完整包

### decodeHeader

```cpp
static bool decodeHeader(const uint8_t* data, size_t len, PacketHeader& header);
```

- `data` 长度至少需要 `HEADER_SIZE` (13) 字节
- 成功时 `header` 字段已转换为主机字节序
- 返回 `false` = 数据不足

### validateHeader

```cpp
static bool validateHeader(const PacketHeader& header);
```

校验规则：
- `magic == 0xABCD`
- `version == 0x01`
- `length <= 1048576` (MAX_PACKET_BYTES)

## 使用示例

```cpp
// 编码
std::vector<uint8_t> body = {0x01, 0x02, 0x03};
auto packet = ProtocolCodec::encode(1002, 1, body);
// packet.size() == 13 + 3 == 16

// 解码
PacketHeader header;
if (ProtocolCodec::decodeHeader(packet.data(), packet.size(), header)) {
    if (ProtocolCodec::validateHeader(header)) {
        // header.cmdId == 1002
        // header.seqNum == 1
        // header.length == 3
    }
}
```
