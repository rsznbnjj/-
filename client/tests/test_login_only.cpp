// Test: Login with existing user + error conditions
// Build: cmake --build build_client --target test_login_only --config Release
#include <QCoreApplication>
#include <QTimer>
#include <QJsonDocument>
#include <QJsonObject>
#include <cstdio>
#include <cstdint>
#include "network/NetworkManager.h"

static int testsPassed = 0;
static int testsFailed = 0;
static int testCount = 0;

#define TEST(name, expr) do { \
    testCount++; \
    if (!(expr)) { printf("[FAIL] %s\n", name); testsFailed++; } \
    else { printf("[PASS] %s\n", name); testsPassed++; } \
    fflush(stdout); \
} while(0)

enum class Stage {
    Init,
    Handshake,
    WrongLoginSent,
    GotWrongResp,
    LoginSent,
    GotLoginResp,
    Done
};

int main(int argc, char* argv[]) {
    QCoreApplication app(argc, argv);

    printf("=== Login + Error Handling Test ===\n");
    fflush(stdout);

    NetworkManager nm;
    nm.setServerFingerprint("SHA256:9c454523bb13e9fdb164ddb7388164a8a58a94a3ec014f2274f63f25c27c927d");

    Stage stage = Stage::Init;
    int errorCount = 0;
    bool loginStage1 = false;  // first login test completed

    QObject::connect(&nm, &NetworkManager::handshakeDone, [&]() {
        printf("[OK] HANDSHAKE complete\n");
        TEST("Encrypted after handshake", nm.isEncrypted());
        stage = Stage::Handshake;

        // Test 1: Login with wrong password
        printf("[SEND] CMD_LOGIN (1002) - wrong password\n");
        QJsonObject req;
        req["username"] = "testuser123";
        req["password"] = "wrongpassword";
        QByteArray j = QJsonDocument(req).toJson(QJsonDocument::Compact);
        nm.sendPacket(1002, std::vector<uint8_t>(j.begin(), j.end()));
        stage = Stage::WrongLoginSent;
    });

    QObject::connect(&nm, &NetworkManager::disconnected, [&]() {
        printf("[WARN] DISCONNECTED\n");
        fflush(stdout);
    });

    QObject::connect(&nm, &NetworkManager::errorOccurred, [&](const QString& msg) {
        printf("[ERROR] %s\n", msg.toUtf8().constData());
        fflush(stdout);
        errorCount++;
    });

    QObject::connect(&nm, &NetworkManager::packetReceived,
        [&](quint16 cmdId, const QByteArray& body) {
            QJsonObject r = QJsonDocument::fromJson(body).object();
            int code = r["code"].toInt(-1);

            if (cmdId == 1002) {
                if (stage == Stage::WrongLoginSent) {
                    // First response - should be login failure (wrong password)
                    printf("[RECV] Login response: code=%d msg=%s\n",
                           code, r["message"].toString().toUtf8().constData());
                    TEST("Wrong password returns ERR_LOGIN_FAILED (1002)",
                         code == 1002);
                    TEST("Error message is generic", 
                         r["message"].toString() == "Invalid username or password");
                    stage = Stage::GotWrongResp;

                    // Test 2: Login with correct password
                    printf("[SEND] CMD_LOGIN (1002) - correct password\n");
                    QJsonObject req;
                    req["username"] = "testuser123";
                    req["password"] = "pass1234";
                    QByteArray j = QJsonDocument(req).toJson(QJsonDocument::Compact);
                    nm.sendPacket(1002, std::vector<uint8_t>(j.begin(), j.end()));
                    stage = Stage::LoginSent;

                } else if (stage == Stage::LoginSent) {
                    // Second response - should be login success
                    printf("[RECV] Login response: code=%d\n", code);
                    TEST("Correct login returns ERR_SUCCESS (0)", code == 0);
                    TEST("SessionId present", !r["sessionId"].toString().isEmpty());
                    TEST("Has userInfo", r.contains("userInfo"));
                    
                    QJsonObject u = r["userInfo"].toObject();
                    TEST("userInfo has uid > 0", u["uid"].toInt() > 0);
                    TEST("userInfo has username", !u["username"].toString().isEmpty());
                    TEST("userInfo has rating", u.contains("rating"));
                    TEST("userInfo has coins", u.contains("coins"));
                    
                    stage = Stage::GotLoginResp;

                    // Test 3: Logout test (empty body, no real effect)
                    // Actually just complete the test - all login scenarios verified
                    printf("[OK] All login scenarios verified\n");
                    stage = Stage::Done;
                    QTimer::singleShot(200, &app, &QCoreApplication::quit);
                }
            }
        });

    printf("Connecting...\n"); fflush(stdout);
    nm.connectToServer("192.168.84.129", 9527);

    QTimer::singleShot(20000, &app, [&]() {
        printf("[FAIL] TIMEOUT (stage=%d)\n", (int)stage);
        fflush(stdout);
        app.quit();
    });

    app.exec();

    printf("\n=== RESULTS ===\n");
    printf("Tests: %d passed, %d failed (of %d)\n", testsPassed, testsFailed, testCount);
    printf("Errors: %d\n", errorCount);
    fflush(stdout);

    return (testsFailed == 0) ? 0 : 1;
}
