#include "handler/AccountHandler.h"
#include "network/Connection.h"
#include "db/UserDao.h"
#include "db/RedisPool.h"
#include "db/SecurityAuditLogger.h"
#include "common/Logger.h"

#include <nlohmann/json.hpp>
#include <crypt.h>
#include <openssl/rand.h>
#include <random>
#include <sstream>
#include <iomanip>
#include <cstring>
#include <ctime>

namespace gomoku {

using json = nlohmann::json;

// ============================================================================
// Construction
// ============================================================================

AccountHandler::AccountHandler(UserDao& userDao, RedisPool& redis, SecurityAuditLogger& audit)
    : userDao_(userDao), redis_(redis), audit_(audit)
{
}

AccountHandler::~AccountHandler() = default;

// ============================================================================
// JSON helpers
// ============================================================================

std::string AccountHandler::jerr(int code, const std::string& msg) {
    json j;
    j["code"] = code;
    j["message"] = msg;
    return j.dump();
}

std::string AccountHandler::jok(const std::string& extra) {
    if (extra.empty()) return R"({"code":0,"message":"ok"})";
    std::string result = R"({"code":0,"message":"ok",)" + extra + "}";
    return result;
}

std::string AccountHandler::jsonQuote(const std::string& s) {
    json j = s;
    return j.dump();
}

std::string AccountHandler::getClientIp(ConnectionPtr conn, const std::string& fallback) {
    if (!conn) return fallback;
    return conn->remoteAddr();
}

// ============================================================================
// Password hashing (bcrypt via crypt(), cost=12)
// ============================================================================

static const char BASE64_CHARS[] =
    "./ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789";

std::string AccountHandler::hashPassword(const std::string& password) {
    // Generate 16 random bytes for salt (bcrypt uses 128-bit salt)
    unsigned char rnd[16];
    if (RAND_bytes(rnd, sizeof(rnd)) != 1) {
        // Fallback: use random_device
        std::random_device rd;
        std::mt19937 gen(rd());
        std::uniform_int_distribution<int> dist(0, 255);
        for (int i = 0; i < 16; i++) rnd[i] = static_cast<unsigned char>(dist(gen));
    }

    // Encode to bcrypt base64 (22 chars)
    char saltB64[23];
    for (int i = 0; i < 16; i++) {
        saltB64[i] = BASE64_CHARS[rnd[i] & 63];
    }
    // Pad to 22 chars
    for (int i = 16; i < 22; i++) {
        saltB64[i] = BASE64_CHARS[0];
    }
    saltB64[22] = '\0';

    char setting[64];
    snprintf(setting, sizeof(setting), "$2b$12$%s", saltB64);

    char* hash = crypt(password.c_str(), setting);
    if (!hash || hash[0] == '*') {
        LOG_ERROR("bcrypt hash failed");
        return "";
    }
    return std::string(hash);
}

bool AccountHandler::verifyPassword(const std::string& password, const std::string& hash) {
    if (hash.empty()) return false;
    char* result = crypt(password.c_str(), hash.c_str());
    if (!result) return false;
    return (strcmp(result, hash.c_str()) == 0);
}

// ============================================================================
// Validation
// ============================================================================

bool AccountHandler::validateUsername(const std::string& username, std::string& error) {
    if (username.size() < 4 || username.size() > 16) {
        error = "Username must be 4-16 characters";
        return false;
    }
    if (!std::isalpha(static_cast<unsigned char>(username[0]))) {
        error = "Username must start with a letter";
        return false;
    }
    for (char c : username) {
        if (!std::isalnum(static_cast<unsigned char>(c)) && c != '_') {
            error = "Username can only contain letters, numbers, and underscores";
            return false;
        }
    }
    return true;
}

bool AccountHandler::validatePassword(const std::string& password, std::string& error) {
    if (password.size() < 8 || password.size() > 32) {
        error = "Password must be 8-32 characters";
        return false;
    }
    bool hasLetter = false, hasDigit = false;
    for (char c : password) {
        if (std::isalpha(static_cast<unsigned char>(c))) hasLetter = true;
        if (std::isdigit(static_cast<unsigned char>(c))) hasDigit = true;
    }
    if (!hasLetter || !hasDigit) {
        error = "Password must contain at least one letter and one number";
        return false;
    }
    return true;
}

// ============================================================================
// Token generation
// ============================================================================

std::string AccountHandler::generateToken(int len) {
    unsigned char buf[64];
    if (len > 64) len = 64;
    if (RAND_bytes(buf, len) != 1) {
        std::random_device rd;
        std::mt19937 gen(rd());
        std::uniform_int_distribution<int> dist(0, 255);
        for (int i = 0; i < len; i++) buf[i] = static_cast<unsigned char>(dist(gen));
    }
    std::ostringstream oss;
    for (int i = 0; i < len; i++) {
        oss << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(buf[i]);
    }
    return oss.str();
}

// ============================================================================
// Rate limiting (Redis)
// ============================================================================

bool AccountHandler::checkRateLimit(const std::string& key, int maxAttempts, int windowSec) {
    RedisGuard conn(redis_);
    if (!conn.valid()) {
        LOG_WARN("Rate limit check failed: Redis unavailable for key={}", key);
        return false; // Fail open if Redis is down
    }

    redisReply* reply = reinterpret_cast<redisReply*>(
        redisCommand(conn.get(), "INCR rate:%s", key.c_str()));
    if (!reply || reply->type != REDIS_REPLY_INTEGER) {
        if (reply) freeReplyObject(reply);
        return false;
    }

    long long count = reply->integer;
    freeReplyObject(reply);

    if (count == 1) {
        redisReply* expReply = reinterpret_cast<redisReply*>(
            redisCommand(conn.get(), "EXPIRE rate:%s %d", key.c_str(), windowSec));
        if (expReply) freeReplyObject(expReply);
    }

    return count <= maxAttempts;
}

// ============================================================================
// Session management (Redis)
// ============================================================================

std::string AccountHandler::createSession(uint64_t uid, ConnectionPtr conn, const std::string& clientIp) {
    std::string sessionId = generateToken(32);
    int ttl = 86400; // 24 hours

    RedisGuard r(redis_);
    if (!r.valid()) {
        LOG_ERROR("createSession: Redis unavailable for uid={}", uid);
        return "";
    }

    // session:{sid} -> uid (for fast lookup)
    redisReply* r1 = reinterpret_cast<redisReply*>(
        redisCommand(r.get(), "SETEX session:%s %d %llu",
                     sessionId.c_str(), ttl, static_cast<unsigned long long>(uid)));
    if (r1) freeReplyObject(r1);

    // session_meta:{sid} -> metadata hash
    redisReply* r2 = reinterpret_cast<redisReply*>(
        redisCommand(r.get(),
            "HSET session_meta:%s client_ip %s device_fingerprint %s created_at %ld last_seen_at %ld",
            sessionId.c_str(), clientIp.c_str(),
            conn ? conn->deviceFingerprint().c_str() : "unknown",
            static_cast<long>(time(nullptr)), static_cast<long>(time(nullptr))));
    if (r2) freeReplyObject(r2);

    // user:{uid}:sessions -> add sessionId to set
    redisReply* r3 = reinterpret_cast<redisReply*>(
        redisCommand(r.get(), "SADD user:%llu:sessions %s",
                     static_cast<unsigned long long>(uid), sessionId.c_str()));
    if (r3) freeReplyObject(r3);

    // Set connection metadata
    if (conn) {
        conn->setUid(uid);
        conn->setSessionId(sessionId);
    }

    LOG_ACCESS("Session created: sid={} uid={} ip={}", sessionId, uid, clientIp);
    return sessionId;
}

bool AccountHandler::validateSession(const std::string& sessionId, uint64_t& uid) {
    if (sessionId.empty()) return false;
    RedisGuard r(redis_);
    if (!r.valid()) return false;

    redisReply* reply = reinterpret_cast<redisReply*>(
        redisCommand(r.get(), "GET session:%s", sessionId.c_str()));
    if (!reply || reply->type != REDIS_REPLY_STRING) {
        if (reply) freeReplyObject(reply);
        return false;
    }

    uid = strtoull(reply->str, nullptr, 10);
    freeReplyObject(reply);
    return uid > 0;
}

void AccountHandler::destroySession(const std::string& sessionId, uint64_t uid) {
    RedisGuard r(redis_);
    if (!r.valid()) return;

    redisReply* r1 = reinterpret_cast<redisReply*>(
        redisCommand(r.get(), "DEL session:%s", sessionId.c_str()));
    if (r1) freeReplyObject(r1);

    redisReply* r2 = reinterpret_cast<redisReply*>(
        redisCommand(r.get(), "DEL session_meta:%s", sessionId.c_str()));
    if (r2) freeReplyObject(r2);

    redisReply* r3 = reinterpret_cast<redisReply*>(
        redisCommand(r.get(), "SREM user:%llu:sessions %s",
                     static_cast<unsigned long long>(uid), sessionId.c_str()));
    if (r3) freeReplyObject(r3);

    LOG_ACCESS("Session destroyed: sid={} uid={}", sessionId, uid);
}

// ============================================================================
// CMD_REGISTER (1001)
// ============================================================================

std::string AccountHandler::handleRegister(ConnectionPtr conn,
                                            const std::string& jsonBody,
                                            const std::string& clientIp) {
    try {
        json req = json::parse(jsonBody);
        std::string username = req.value("username", "");
        std::string password = req.value("password", "");
        std::string email = req.value("email", "");

        // Validate username
        std::string error;
        if (!validateUsername(username, error)) {
            return jerr(1004, error); // ERR_USERNAME_FORMAT
        }

        // Validate password
        if (!validatePassword(password, error)) {
            return jerr(1003, error); // ERR_PASSWORD_FORMAT
        }

        // Rate limit: register per IP
        std::string ipKey = "reg:" + clientIp;
        if (!checkRateLimit(ipKey, 5, 3600)) {
            return jerr(1009, "Too many registrations from this IP"); // ERR_IP_REGISTER_LIMIT
        }

        // Check username uniqueness
        UserInfo existing;
        if (userDao_.findByUsername(username, existing)) {
            return jerr(1001, "Username already exists"); // ERR_USERNAME_EXISTS
        }

        // Hash password
        std::string passwordHash = hashPassword(password);
        if (passwordHash.empty()) {
            return jerr(9999, "Internal error: password hashing failed");
        }

        // Create user
        uint64_t uid = userDao_.create(username, passwordHash);
        if (uid == 0) {
            // Could be email conflict or DB error
            return jerr(9999, "Failed to create account");
        }

        LOG_ACCESS("User registered: uid={} username={} ip={}", uid, username, clientIp);

        // Return uid in response
        std::string extra = "\"uid\":" + std::to_string(uid) +
                           ",\"username\":" + jsonQuote(username);
        return jok(extra);

    } catch (const json::parse_error& e) {
        return jerr(9999, std::string("Invalid JSON: ") + e.what());
    } catch (const std::exception& e) {
        LOG_ERROR("handleRegister exception: {}", e.what());
        return jerr(9999, "Internal server error");
    }
}

// ============================================================================
// CMD_LOGIN (1002)
// ============================================================================

std::string AccountHandler::handleLogin(ConnectionPtr conn,
                                         const std::string& jsonBody,
                                         const std::string& clientIp) {
    try {
        json req = json::parse(jsonBody);
        std::string username = req.value("username", "");
        std::string password = req.value("password", "");

        if (username.empty() || password.empty()) {
            return jerr(1002, "Username and password required");
        }

        // Rate limit checks
        if (!checkRateLimit("login:ip:" + clientIp, 10, 300)) {
            LOG_AUDIT("Login rate limit: ip={}", clientIp);
            return jerr(1010, "Too many login attempts, try again later");
        }
        if (!checkRateLimit("login:user:" + username, 5, 300)) {
            LOG_AUDIT("Login rate limit: user={}", username);
            return jerr(1010, "Too many login attempts for this account");
        }

        // Look up user
        UserInfo user;
        if (!userDao_.findByUsername(username, user)) {
            // Increment fail counter but don't reveal if user exists
            LOG_AUDIT("Login failed (user not found): username={} ip={}", username, clientIp);
            return jerr(1002, "Invalid username or password");
        }

        // Verify password
        if (!verifyPassword(password, user.passwordHash)) {
            LOG_AUDIT("Login failed (wrong password): uid={} username={} ip={}",
                      user.uid, username, clientIp);
            audit_.logBruteForce(clientIp, username);

            // Increment fail counter for pair
            checkRateLimit("login:pair:" + username + ":" + clientIp, 5, 300);

            return jerr(1002, "Invalid username or password");
        }

        // Create session
        std::string sessionId = createSession(user.uid, conn, clientIp);
        if (sessionId.empty()) {
            return jerr(9999, "Failed to create session");
        }

        // Set connection state to Authed
        if (conn) {
            conn->setState(ConnState::Authed);
        }

        LOG_ACCESS("User logged in: uid={} username={} session={} ip={}",
                   user.uid, username, sessionId, clientIp);

        // Build response
        json userJson;
        userJson["uid"] = user.uid;
        userJson["username"] = user.username;
        userJson["nickname"] = user.nickname;
        userJson["coins"] = user.coin;
        userJson["diamonds"] = user.diamond;
        userJson["wins"] = user.winCount;
        userJson["losses"] = user.loseCount;
        userJson["draws"] = user.drawCount;
        userJson["rating"] = user.rating;

        json resp;
        resp["code"] = 0;
        resp["message"] = "ok";
        resp["sessionId"] = sessionId;
        resp["sessionExpireAt"] = static_cast<uint64_t>(time(nullptr)) + 86400;
        resp["userInfo"] = userJson;

        return resp.dump();

    } catch (const json::parse_error& e) {
        return jerr(9999, std::string("Invalid JSON: ") + e.what());
    } catch (const std::exception& e) {
        LOG_ERROR("handleLogin exception: {}", e.what());
        return jerr(9999, "Internal server error");
    }
}

// ============================================================================
// CMD_LOGOUT (1007)
// ============================================================================

std::string AccountHandler::handleLogout(ConnectionPtr conn, const std::string& jsonBody) {
    try {
        json req = json::parse(jsonBody);
        std::string sessionId = req.value("sessionId", "");

        if (sessionId.empty() && conn) {
            sessionId = conn->sessionId();
        }

        if (!sessionId.empty()) {
            uint64_t uid = conn ? conn->uid() : 0;
            if (uid == 0) {
                validateSession(sessionId, uid);
            }
            destroySession(sessionId, uid);
        }

        if (conn) {
            conn->setState(ConnState::Closing);
            conn->setUid(0);
            conn->setSessionId("");
        }

        LOG_ACCESS("User logged out: fd={}", conn ? conn->fd() : -1);
        return jok();

    } catch (const std::exception& e) {
        LOG_ERROR("handleLogout exception: {}", e.what());
        return jerr(9999, "Internal server error");
    }
}

} // namespace gomoku
