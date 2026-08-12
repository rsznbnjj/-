#include <QApplication>
#include <QMessageBox>
#include <QJsonDocument>
#include <QJsonObject>
#include "LoginWidget.h"
#include "GameMainWindow.h"
#include "network/NetworkManager.h"

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName("gomoku_client");
    app.setApplicationVersion("0.4.0");

    LoginWidget loginWidget;
    GameMainWindow* mainWin = nullptr;

    QObject::connect(loginWidget.network(), &NetworkManager::packetReceived,
        &loginWidget, [&](quint16 cmdId, const QByteArray& body) {
        if (cmdId != 1002) return;
        auto r = QJsonDocument::fromJson(body).object();
        int code = r["code"].toInt(-1);

        if (code == 0) {
            auto* nm = loginWidget.network();
            auto u = r["userInfo"].toObject();

            if (!mainWin) {
                mainWin = new GameMainWindow(nm);
            }

            QString username = u["username"].toString();
            QString userInfo = QJsonDocument(u).toJson(QJsonDocument::Compact);
            mainWin->setCurrentUser(username, userInfo, r["sessionId"].toString());

            loginWidget.hide();
            mainWin->show();

            // Logout -> return to login screen
            QObject::connect(mainWin, &GameMainWindow::logoutRequested,
                &loginWidget, [&]() {
                auto* nm = loginWidget.network();
                nm->setParent(&loginWidget);
                loginWidget.resetForReconnect();
                loginWidget.show();
                if (mainWin) {
                    mainWin->hide();
                }
            });
        } else {
            QMessageBox::warning(nullptr,
                QString::fromUtf8("\u767b\u5f55\u5931\u8d25"),
                r["message"].toString());
        }
    });

    loginWidget.show();
    return app.exec();
}
