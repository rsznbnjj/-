#ifndef GOMOKU_ACCOUNT_HANDLER_H
#define GOMOKU_ACCOUNT_HANDLER_H

#include <memory>
#include <string>
#include <vector>
#include <cstdint>

namespace gomoku {

class Connection;
class UserDao;
class RedisPool;
class SecurityAuditLogger;

using ConnectionPtr = std::shared_ptr<Connection>;

class AccountHandler {
public:
    AccountHandler(UserDao& userDao, RedisPool& redis, SecurityAuditLogger& audit);
    ~AccountHandler();

    // Returns JSON response string for each command.
    // conn may be nullptr for commands that don't need session (register).
    std::string handleRegister(ConnectionPtr conn, const std::string& jsonBody, const std::string& clientIp);
    std::string handleLogin(ConnectionPtr conn, const std::string& jsonBody, const std::string& clientIp);
    std::string handleLogout(ConnectionPtr conn, const std::string& jsonBody);

private:
    // Password hashing (bcrypt via crypt(), cost=12)
    std::string hashPassword(const std::string& password);
    bool verifyPassword(const std::string& password, const std::string& hash);

    // Session management (Redis)
    std::string createSession(uint64_t uid, ConnectionPtr conn, const std::string& clientIp);
    bool validateSession(const std::string& sessionId, uint64_t& uid);
    void destroySession(const std::string& sessionId, uint64_t uid);

    // Rate limiting (Redis)
    bool checkRateLimit(const std::string& key, int maxAttempts, int windowSec);

    // Validation
    bool validateUsername(const std::string& username, std::string& error);
    bool validatePassword(const std::string& password, std::string& error);

    // Helpers
    std::string generateToken(int len = 32);
    std::string jerr(int code, const std::string& msg);
    std::string jok(const std::string& extra = "");
    std::string jsonQuote(const std::string& s);
    std::string getClientIp(ConnectionPtr conn, const std::string& fallback);

    UserDao& userDao_;
    RedisPool& redis_;
    SecurityAuditLogger& audit_;
};

} // namespace gomoku

#endif
