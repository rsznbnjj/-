// Console test: NetworkManager → real server handshake
// Build: cmake --build build_client --target test_nm_live --config Release
#include <QCoreApplication>
#include <QTimer>
#include <cstdio>
#include <cstdint>
#include "network/NetworkManager.h"

int main(int argc, char* argv[]) {
    QCoreApplication app(argc, argv);

    NetworkManager nm;

    // Set server fingerprint for verification
    nm.setServerFingerprint("SHA256:9c454523bb13e9fdb164ddb7388164a8a58a94a3ec014f2274f63f25c27c927d");

    QObject::connect(&nm, &NetworkManager::connected, []() {
        printf("[OK] TCP connected\n"); fflush(stdout);
    });

    QObject::connect(&nm, &NetworkManager::handshakeDone, [&]() {
        printf("[OK] HANDSHAKE COMPLETE! Encrypted=%d\n", (int)nm.isEncrypted());
        fflush(stdout);
        QTimer::singleShot(500, &app, &QCoreApplication::quit);
    });

    QObject::connect(&nm, &NetworkManager::disconnected, [&]() {
        printf("[WARN] DISCONNECTED (state=%d)\n", (int)nm.state());
        fflush(stdout);
        QTimer::singleShot(100, &app, &QCoreApplication::quit);
    });

    QObject::connect(&nm, &NetworkManager::errorOccurred, [&](const QString& msg) {
        printf("[FAIL] ERROR: %s\n", msg.toUtf8().constData());
        fflush(stdout);
        QTimer::singleShot(100, &app, &QCoreApplication::quit);
    });

    QObject::connect(&nm, &NetworkManager::packetReceived,
        [](quint16 cmdId, const QByteArray& body) {
            printf("[INFO] Packet cmdId=%u bodyLen=%d\n", cmdId, (int)body.size());
            fflush(stdout);
        });

    printf("=== NetworkManager Live Test ===\n");
    printf("Target: 192.168.84.129:9527\n");
    printf("State before connect: %d (expect 0=Disconnected)\n", (int)nm.state());
    fflush(stdout);

    nm.connectToServer("192.168.84.129", 9527);

    printf("State after connectToServer: %d (expect 1=Connecting)\n", (int)nm.state());
    fflush(stdout);

    // Timeout after 15 seconds
    QTimer::singleShot(15000, &app, [&]() {
        printf("[FAIL] TIMEOUT - no handshake completion\n");
        fflush(stdout);
        app.quit();
    });

    int ret = app.exec();
    printf("Exit code: %d\n", ret);
    printf("Final state: %d (expect 3=Connected)\n", (int)nm.state());
    printf("Encrypted: %d\n", (int)nm.isEncrypted());
    fflush(stdout);
    return (ret == 0 && nm.isEncrypted()) ? 0 : 1;
}
