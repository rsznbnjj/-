// Comprehensive end-to-end test: handshake → register → login
// Build: cmake --build build_client --target test_account_e2e --config Release
#include <QCoreApplication>
#include <QTimer>
#include <QJsonDocument>
#include <QJsonObject>
#include <cstdio>
#include <cstdint>
#include <string>
#include <ctime>
#include "network/NetworkManager.h"

static int testsPassed = 0;
static int testsFailed = 0;
static int testCount = 0;

#define TEST(name, expr) do { \
    testCount++; \
    if (!(expr)) { \
        printf("[FAIL] %s\n", name); \
        testsFailed++; \
    } else { \
        printf("[PASS] %s\n", name); \
        testsPassed++; \
    } \
    fflush(stdout); \
} while(0)

int main(int argc, char* argv[]) {
    QCoreApplication app(argc, argv);

    // Generate unique username with timestamp (must be 4-16 chars)
    char username[64];
    std::srand(static_cast<unsigned>(std::time(nullptr)));
    std::snprintf(username, sizeof(username), "te_%d_%d",
                  static_cast<int>(std::time(nullptr) % 10000),
                  std::rand() % 100);
    std::string password = "pass1234";
    std::string email = std::string(username) + "@test.com";

    printf("=== Account E2E Test ===\n");
    printf("Username: %s\n", username);
    printf("Password: %s\n", password.c_str());
    printf("Email: %s\n", email.c_str());
    fflush(stdout);

    NetworkManager nm;
    nm.setServerFingerprint("SHA256:9c454523bb13e9fdb164ddb7388164a8a58a94a3ec014f2274f63f25c27c927d");

    enum class Stage {
        Init,
        Handshake,
        GotCode,
        Registered,
        LoggedIn,
        Failed
    };
    Stage stage = Stage::Init;
    int errorCount = 0;
    QString sessionId;
    QString lastError;

    QObject::connect(&nm, &NetworkManager::connected, []() {
        printf("[OK] TCP connected\n"); fflush(stdout);
    });

    QObject::connect(&nm, &NetworkManager::handshakeDone, [&]() {
        printf("[OK] HANDSHAKE complete! Encrypted=%d\n", (int)nm.isEncrypted());
        fflush(stdout);
        TEST("Handshake establishes encryption", nm.isEncrypted());

        stage = Stage::Handshake;

        // Step 1: Request verification code
        printf("[SEND] CMD_SEND_VERIFY_CODE (1006)\n");
        QJsonObject req;
        req["email"] = QString::fromStdString(email);
        QByteArray j = QJsonDocument(req).toJson(QJsonDocument::Compact);
        nm.sendPacket(1006, std::vector<uint8_t>(j.begin(), j.end()));
    });

    QObject::connect(&nm, &NetworkManager::disconnected, [&]() {
        printf("[WARN] DISCONNECTED (state=%d)\n", (int)nm.state());
        fflush(stdout);
        if (stage != Stage::LoggedIn) {
            stage = Stage::Failed;
            errorCount++;
        }
        QTimer::singleShot(100, &app, &QCoreApplication::quit);
    });

    QObject::connect(&nm, &NetworkManager::errorOccurred, [&](const QString& msg) {
        printf("[ERROR] %s\n", msg.toUtf8().constData());
        fflush(stdout);
        lastError = msg;
        errorCount++;
        QTimer::singleShot(100, &app, &QCoreApplication::quit);
    });

    QObject::connect(&nm, &NetworkManager::packetReceived,
        [&](quint16 cmdId, const QByteArray& body) {
            printf("[RECV] cmdId=%u bodyLen=%d\n", cmdId, (int)body.size());
            fflush(stdout);

            QJsonObject r = QJsonDocument::fromJson(body).object();
            int code = r["code"].toInt(-1);

            if (cmdId == 1006) {
                // Verify code response
                TEST("Verify code response has code field", code >= 0);
                TEST("Verify code response message not empty", !r["message"].toString().isEmpty());
                if (code == 0) {
                    QString verifyCode = r["verifyCode"].toString();
                    printf("[GOT] Verify code: %s\n", verifyCode.toUtf8().constData());
                    TEST("Verify code is 4 digits", verifyCode.length() == 4);
                    stage = Stage::GotCode;

                    // Step 2: Register
                    printf("[SEND] CMD_REGISTER (1001)\n");
                    QJsonObject reg;
                    reg["username"] = QString::fromStdString(username);
                    reg["password"] = QString::fromStdString(password);
                    reg["email"] = QString::fromStdString(email);
                    reg["code"] = verifyCode;
                    QByteArray j = QJsonDocument(reg).toJson(QJsonDocument::Compact);
                    nm.sendPacket(1001, std::vector<uint8_t>(j.begin(), j.end()));
                } else {
                    stage = Stage::Failed;
                    errorCount++;
                    printf("[FAIL] Verify code request failed: %s\n",
                           r["message"].toString().toUtf8().constData());
                    QTimer::singleShot(100, &app, &QCoreApplication::quit);
                }
            } else if (cmdId == 1001) {
                // Register response
                if (code == 0) {
                    printf("[OK] Register success! uid=%d\n", r["uid"].toInt());
                    TEST("Register response has uid > 0", r["uid"].toInt() > 0);
                    TEST("Register response has username", !r["username"].toString().isEmpty());
                    stage = Stage::Registered;

                    // Step 3: Login
                    printf("[SEND] CMD_LOGIN (1002)\n");
                    QJsonObject login;
                    login["username"] = QString::fromStdString(username);
                    login["password"] = QString::fromStdString(password);
                    QByteArray j = QJsonDocument(login).toJson(QJsonDocument::Compact);
                    nm.sendPacket(1002, std::vector<uint8_t>(j.begin(), j.end()));
                } else if (code == 1001) {
                    // Username already exists - try login directly
                    printf("[WARN] Username exists, trying login instead\n");
                    stage = Stage::Registered;  // skip to login
                    QJsonObject login;
                    login["username"] = QString::fromStdString(username);
                    login["password"] = QString::fromStdString(password);
                    QByteArray j = QJsonDocument(login).toJson(QJsonDocument::Compact);
                    nm.sendPacket(1002, std::vector<uint8_t>(j.begin(), j.end()));
                } else {
                    stage = Stage::Failed;
                    errorCount++;
                    printf("[FAIL] Register failed: code=%d msg=%s\n",
                           code, r["message"].toString().toUtf8().constData());
                    QTimer::singleShot(100, &app, &QCoreApplication::quit);
                }
            } else if (cmdId == 1002) {
                // Login response
                if (code == 0) {
                    sessionId = r["sessionId"].toString();
                    QJsonObject u = r["userInfo"].toObject();
                    printf("[OK] LOGIN SUCCESS!\n");
                    printf("  sessionId: %s\n", sessionId.toUtf8().constData());
                    printf("  userInfo.username: %s\n", u["username"].toString().toUtf8().constData());
                    printf("  userInfo.rating: %d\n", u["rating"].toInt());
                    printf("  userInfo.coins: %d\n", u["coins"].toInt());

                    TEST("Login code is 0", code == 0);
                    TEST("SessionId not empty", !sessionId.isEmpty());
                    TEST("Username matches", u["username"].toString() == QString::fromStdString(username));
                    TEST("SessionExpireAt > 0", r["sessionExpireAt"].toVariant().toULongLong() > 0);

                    stage = Stage::LoggedIn;
                    QTimer::singleShot(100, &app, &QCoreApplication::quit);
                } else {
                    stage = Stage::Failed;
                    errorCount++;
                    printf("[FAIL] Login failed: code=%d msg=%s\n",
                           code, r["message"].toString().toUtf8().constData());
                    QTimer::singleShot(100, &app, &QCoreApplication::quit);
                }
            }
        });

    printf("Connecting to 192.168.84.129:9527...\n");
    fflush(stdout);
    nm.connectToServer("192.168.84.129", 9527);

    // Timeout after 20 seconds
    QTimer::singleShot(20000, &app, [&]() {
        printf("[FAIL] TIMEOUT - test did not complete (stage=%d)\n", (int)stage);
        fflush(stdout);
        app.quit();
    });

    int ret = app.exec();

    printf("\n=== RESULTS ===\n");
    printf("Tests: %d passed, %d failed (of %d)\n", testsPassed, testsFailed, testCount);
    printf("Final stage: %d (3=LoggedIn)\n", (int)stage);
    fflush(stdout);

    return (testsFailed == 0 && stage == Stage::LoggedIn) ? 0 : 1;
}
