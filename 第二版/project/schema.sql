-- ============================================================
-- Gomoku Online 数据库初始化脚本
-- 兼容 MySQL 8.0+
-- 字符集: utf8mb4, 排序规则: utf8mb4_unicode_ci
-- 引擎: InnoDB
-- ============================================================

CREATE DATABASE IF NOT EXISTS gomoku
    CHARACTER SET utf8mb4
    COLLATE utf8mb4_unicode_ci;

USE gomoku;

-- -----------------------------------------------------------
-- 1. users - 用户表
-- -----------------------------------------------------------
CREATE TABLE IF NOT EXISTS users (
    uid          BIGINT UNSIGNED NOT NULL AUTO_INCREMENT PRIMARY KEY,
    username     VARCHAR(32)     NOT NULL,
    password_hash VARCHAR(255)   NOT NULL COMMENT 'BCrypt cost=12',
    nickname     VARCHAR(32)     NOT NULL DEFAULT '',
    coin         INT UNSIGNED    NOT NULL DEFAULT 0 COMMENT '金币',
    diamond      INT UNSIGNED    NOT NULL DEFAULT 0 COMMENT '钻石',
    rating       INT             NOT NULL DEFAULT 1000 COMMENT '天梯分',
    win_count    INT UNSIGNED    NOT NULL DEFAULT 0,
    lose_count   INT UNSIGNED    NOT NULL DEFAULT 0,
    draw_count   INT UNSIGNED    NOT NULL DEFAULT 0,
    max_streak   INT UNSIGNED    NOT NULL DEFAULT 0 COMMENT '最长连胜',
    cur_streak   INT UNSIGNED    NOT NULL DEFAULT 0 COMMENT '当前连胜',
    daily_coin   INT UNSIGNED    NOT NULL DEFAULT 0 COMMENT '当日已获得金币',
    daily_coin_date DATE        NULL COMMENT '金币统计日期',
    created_at   DATETIME        NOT NULL DEFAULT CURRENT_TIMESTAMP,
    updated_at   DATETIME        NOT NULL DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP,

    UNIQUE KEY uk_username (username),
    INDEX idx_rating (rating),
    INDEX idx_daily_coin (uid, daily_coin_date)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

-- -----------------------------------------------------------
-- 2. rooms - 房间表
-- -----------------------------------------------------------
CREATE TABLE IF NOT EXISTS rooms (
    room_id       BIGINT UNSIGNED NOT NULL AUTO_INCREMENT PRIMARY KEY,
    creator_uid   BIGINT UNSIGNED NOT NULL,
    name          VARCHAR(64)     NOT NULL DEFAULT '',
    password_hash VARCHAR(255)    NULL COMMENT 'BCrypt, NULL=无密码',
    max_players   TINYINT UNSIGNED NOT NULL DEFAULT 2,
    player_count  TINYINT UNSIGNED NOT NULL DEFAULT 0,
    status        TINYINT UNSIGNED NOT NULL DEFAULT 0 COMMENT '0=等待中, 1=游戏中, 2=结算中, 3=已关闭',
    board_size    TINYINT UNSIGNED NOT NULL DEFAULT 15,
    time_limit    INT UNSIGNED    NOT NULL DEFAULT 900 COMMENT '总时限(秒)',
    created_at    DATETIME        NOT NULL DEFAULT CURRENT_TIMESTAMP,

    INDEX idx_status (status),
    INDEX idx_creator (creator_uid)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

-- -----------------------------------------------------------
-- 3. game_records - 对局记录表
-- -----------------------------------------------------------
CREATE TABLE IF NOT EXISTS game_records (
    id            BIGINT UNSIGNED NOT NULL AUTO_INCREMENT PRIMARY KEY,
    room_id       BIGINT UNSIGNED NOT NULL,
    black_uid     BIGINT UNSIGNED NOT NULL COMMENT '黑方',
    white_uid     BIGINT UNSIGNED NOT NULL COMMENT '白方',
    winner        BIGINT UNSIGNED NULL COMMENT '胜者uid, NULL=平局/未结算',
    result_type   TINYINT UNSIGNED NOT NULL DEFAULT 0 COMMENT '0=进行中, 1=正常结束, 2=认输, 3=超时, 4=断线, 5=和棋',
    steps         MEDIUMTEXT      NULL COMMENT 'JSON: 落子序列',
    move_count    INT UNSIGNED    NOT NULL DEFAULT 0,
    duration_sec  INT UNSIGNED    NOT NULL DEFAULT 0,
    status        TINYINT UNSIGNED NOT NULL DEFAULT 0 COMMENT '0=进行中, 1=已结算, 2=异常待补偿',
    created_at    DATETIME        NOT NULL DEFAULT CURRENT_TIMESTAMP,
    settled_at    DATETIME        NULL,

    INDEX idx_room (room_id),
    INDEX idx_players (black_uid, white_uid),
    INDEX idx_status (status)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

-- -----------------------------------------------------------
-- 4. shop_items - 商品表
-- -----------------------------------------------------------
CREATE TABLE IF NOT EXISTS shop_items (
    item_id       INT UNSIGNED    NOT NULL AUTO_INCREMENT PRIMARY KEY,
    name          VARCHAR(64)     NOT NULL,
    description   VARCHAR(255)    NOT NULL DEFAULT '',
    item_type     TINYINT UNSIGNED NOT NULL DEFAULT 0 COMMENT '1=棋盘, 2=棋子, 3=特效, 4=头像',
    price_coin    INT UNSIGNED    NOT NULL DEFAULT 0,
    price_diamond INT UNSIGNED    NOT NULL DEFAULT 0,
    stock         INT UNSIGNED    NOT NULL DEFAULT 0 COMMENT '0=不限量',
    created_at    DATETIME        NOT NULL DEFAULT CURRENT_TIMESTAMP
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

-- -----------------------------------------------------------
-- 5. user_items - 用户道具表
-- -----------------------------------------------------------
CREATE TABLE IF NOT EXISTS user_items (
    id            BIGINT UNSIGNED NOT NULL AUTO_INCREMENT PRIMARY KEY,
    uid           BIGINT UNSIGNED NOT NULL,
    item_id       INT UNSIGNED    NOT NULL,
    equipped      TINYINT UNSIGNED NOT NULL DEFAULT 0 COMMENT '0=未装备, 1=已装备',
    purchased_at  DATETIME        NOT NULL DEFAULT CURRENT_TIMESTAMP,

    UNIQUE KEY uk_uid_item (uid, item_id),
    INDEX idx_uid (uid)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

-- -----------------------------------------------------------
-- 6. coin_logs - 金币流水表
-- -----------------------------------------------------------
CREATE TABLE IF NOT EXISTS coin_logs (
    id            BIGINT UNSIGNED NOT NULL AUTO_INCREMENT PRIMARY KEY,
    uid           BIGINT UNSIGNED NOT NULL,
    amount        INT             NOT NULL COMMENT '正数=收入, 负数=支出',
    log_type      TINYINT UNSIGNED NOT NULL DEFAULT 0 COMMENT '1=对局奖励, 2=商城消费, 3=每日登录, 4=补偿',
    source        VARCHAR(64)     NOT NULL DEFAULT '' COMMENT '来源描述',
    balance_after INT UNSIGNED    NOT NULL COMMENT '变动后余额',
    created_at    DATETIME        NOT NULL DEFAULT CURRENT_TIMESTAMP,

    INDEX idx_uid_time (uid, created_at)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

-- -----------------------------------------------------------
-- 7. security_audit_logs - 安全审计日志表 (按月分区, 保留90天)
-- -----------------------------------------------------------
CREATE TABLE IF NOT EXISTS security_audit_logs (
    id            BIGINT UNSIGNED NOT NULL AUTO_INCREMENT,
    event_type    VARCHAR(32)     NOT NULL COMMENT 'handshake_fail/replay_attack/brute_force/password_reset/session_risk/ip_mismatch',
    uid           BIGINT UNSIGNED NULL COMMENT '关联用户, 可为空',
    ip            VARCHAR(45)     NOT NULL,
    details       TEXT            NULL COMMENT 'JSON格式详细信息',
    created_at    DATETIME        NOT NULL DEFAULT CURRENT_TIMESTAMP,

    PRIMARY KEY (id, created_at),
    INDEX idx_event_type (event_type),
    INDEX idx_created (created_at),
    INDEX idx_uid (uid)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci
  PARTITION BY RANGE (TO_DAYS(created_at)) (
    PARTITION p_init VALUES LESS THAN (0)
);

-- -----------------------------------------------------------
-- 初始数据：默认商品
-- -----------------------------------------------------------
INSERT IGNORE INTO shop_items (item_id, name, description, item_type, price_coin, price_diamond) VALUES
(1, '经典棋盘',   '经典木质棋盘',     1, 0,    0),
(2, '碳纤维棋盘', '赛博朋克风格棋盘', 1, 500,  0),
(3, '翡翠棋盘',   '玉石质感棋盘',     1, 0,    50),
(4, '经典棋子',   '黑白棋子',         2, 0,    0),
(5, '霓虹棋子',   '发光棋子',         2, 300,  0),
(6, '钻石棋子',   '闪耀棋子',         2, 0,    100),
(7, '落子特效-星', '落子时星光特效',  3, 200,  0),
(8, '落子特效-焰', '落子时火焰特效',  3, 0,    30),
(9, '默认头像',   '默认头像',         4, 0,    0),
(10,'VIP头像',    'VIP专属头像',      4, 0,    80);
