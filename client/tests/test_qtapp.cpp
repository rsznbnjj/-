#include <QApplication>
#include <QTimer>
#include <cstdio>
#include "network/NetworkManager.h"

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);

    NetworkManager nm;
    nm.setServerFingerprint("SHA256:9c454523bb13e9fdb164ddb7388164a8a58a94a3ec014f2274f63f25c27c927d");

    QObject::connect(&nm, &NetworkManager::connected, []() { printf("[OK] TCP\n"); fflush(stdout); });
    QObject::connect(&nm, &NetworkManager::handshakeDone, [&]() { printf("[OK] HANDSHAKE! Enc=%d\n", (int)nm.isEncrypted()); fflush(stdout); QTimer::singleShot(500, &app, &QApplication::quit); });
    QObject::connect(&nm, &NetworkManager::disconnected, [&]() { printf("[WARN] DISCONNECTED\n"); fflush(stdout); QTimer::singleShot(100, &app, &QApplication::quit); });
    QObject::connect(&nm, &NetworkManager::errorOccurred, [&](const QString& msg) { printf("[FAIL] %s\n", msg.toUtf8().constData()); fflush(stdout); QTimer::singleShot(100, &app, &QApplication::quit); });

    QTimer::singleShot(0, [&]() {
        printf("Connecting...\n"); fflush(stdout);
        nm.connectToServer("192.168.84.129", 9527);
    });

    QTimer::singleShot(15000, &app, [&]() { printf("[TIMEOUT]\n"); app.quit(); });
    return app.exec();
}
