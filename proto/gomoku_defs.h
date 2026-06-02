#ifndef GOMOKU_DEFS_H
#define GOMOKU_DEFS_H

// ============================================================================
// Shared protocol definitions — single source of truth
// Generated from proto/gomoku.proto (enum Command)
// Both client and server must include this header.
// ============================================================================

#include <cstdint>
#include <cstddef>

// ── Magic + Version ──
static constexpr uint16_t PACKET_MAGIC      = 0xABCD;
static constexpr uint8_t  PROTO_VERSION     = 0x01;
static constexpr size_t   HEADER_SIZE       = 13;  // sizeof(PacketHeader) = 2+1+4+2+4
static constexpr uint32_t MAX_PACKET_BYTES  = 1048576;

// ── Command IDs (matches proto/gomoku.proto enum Command) ──
enum CommandId : uint16_t {
    // General / Handshake / Heartbeat (9000-9099)
    CMD_HEARTBEAT           = 9000,
    CMD_CLIENT_HELLO        = 9001,
    CMD_SERVER_HELLO        = 9002,
    CMD_HANDSHAKE_FINISH    = 9003,
    CMD_HEARTBEAT_ACK       = 9004,
    CMD_TIME_SYNC_NOTIFY    = 9005,
    CMD_TIME_OUT_NOTIFY     = 9006,

    // Account (1000-1999)
    CMD_REGISTER            = 1001,
    CMD_LOGIN               = 1002,
    CMD_VERIFY_RESET_IDENTITY = 1003,
    CMD_CHANGE_PASSWORD     = 1004,
    CMD_RESET_PASSWORD      = 1005,
    CMD_SEND_VERIFY_CODE    = 1006,
    CMD_LOGOUT              = 1007,

    // Lobby / Chat / Ranking (2000-2999)
    CMD_ROOM_LIST           = 2001,
    CMD_ROOM_LIST_UPDATE_NOTIFY = 2002,
    CMD_ONLINE_COUNT_NOTIFY = 2003,
    CMD_LOBBY_CHAT          = 2004,
    CMD_LOBBY_CHAT_NOTIFY   = 2005,
    CMD_ROOM_CHAT           = 2006,
    CMD_RANK_LIST           = 2007,

    // Room / Game (3000-3999)
    CMD_CREATE_ROOM         = 3001,
    CMD_JOIN_ROOM           = 3002,
    CMD_RANDOM_JOIN         = 3003,
    CMD_LEAVE_ROOM          = 3004,
    CMD_READY               = 3005,
    CMD_READY_NOTIFY        = 3006,
    CMD_GAME_START_NOTIFY   = 3007,
    CMD_PLACE_STONE         = 3008,
    CMD_PLACE_STONE_NOTIFY  = 3009,
    CMD_UNDO_REQUEST        = 3010,
    CMD_UNDO_RESPONSE       = 3011,
    CMD_UNDO_NOTIFY         = 3012,
    CMD_DRAW_REQUEST        = 3013,
    CMD_DRAW_RESPONSE       = 3014,
    CMD_SURRENDER           = 3015,
    CMD_GAME_OVER_NOTIFY    = 3016,

    // Shop (4000-4999)
    CMD_SHOP_LIST           = 4001,
    CMD_BUY_ITEM            = 4002,
    CMD_USE_ITEM            = 4003,
};

// ── Error codes (matches proto/gomoku.proto enum ErrorCode) ──
enum ErrorCode : int32_t {
    ERR_SUCCESS              = 0,
    ERR_USERNAME_EXISTS      = 1001,
    ERR_LOGIN_FAILED         = 1002,
    ERR_PASSWORD_FORMAT      = 1003,
    ERR_USERNAME_FORMAT      = 1004,
    ERR_SESSION_INVALID      = 1005,
    ERR_EMAIL_REGISTERED     = 1006,
    ERR_VERIFY_CODE          = 1007,
    ERR_EMAIL_RATE_LIMIT     = 1008,
    ERR_IP_REGISTER_LIMIT    = 1009,
    ERR_LOGIN_RATE_LIMIT     = 1010,
    ERR_OLD_PASSWORD         = 1011,
    ERR_SERVER_AUTH_FAILED   = 1012,
    ERR_REPLAY_DETECTED      = 1013,
    ERR_DEVICE_MISMATCH      = 1014,
    ERR_ROOM_NOT_FOUND       = 2001,
    ERR_ROOM_FULL            = 2002,
    ERR_ROOM_PASSWORD        = 2003,
    ERR_ALREADY_IN_ROOM      = 2004,
    ERR_NOT_IN_ROOM          = 2005,
    ERR_NOT_YOUR_TURN        = 2006,
    ERR_INVALID_MOVE         = 2007,
    ERR_ROOM_IN_GAME         = 2008,
    ERR_UNDO_LIMIT           = 2009,
    ERR_PENDING_REQUEST      = 2010,
    ERR_ROOM_VERSION         = 2011,
    ERR_INSUFFICIENT_COINS   = 3001,
    ERR_INSUFFICIENT_DIAMONDS = 3002,
    ERR_ITEM_OWNED           = 3003,
    ERR_ITEM_NOT_FOUND       = 3004,
    ERR_DAILY_LIMIT          = 3005,
    ERR_INTERNAL             = 9999,
};

#endif // GOMOKU_DEFS_H
