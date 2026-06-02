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
    app.setApplicationVersion("0.3.0");

    LoginWidget loginWidget;

    QObject::connect(loginWidget.network(), &NetworkManager::packetReceived,
        &loginWidget, [&](quint16 cmdId, const QByteArray& body) {
        if (cmdId != 1002) return;
        auto r = QJsonDocument::fromJson(body).object();
        int code = r["code"].toInt(-1);

        if (code == 0) {
            auto* nm = loginWidget.network();
            auto* gw = new GameMainWindow(nm);
            auto u = r["userInfo"].toObject();
            gw->setCurrentUser(
                u["username"].toString(),
                QString("%1  Lv.%2  金币:%3")
                    .arg(u["username"].toString())
                    .arg(u["rating"].toInt())
                    .arg(u["coins"].toInt()),
                r["sessionId"].toString());
            loginWidget.hide();
            gw->show();
            // Logout → return to login screen instead of quitting
            QObject::connect(gw, &GameMainWindow::logoutRequested, &loginWidget, [gw, &loginWidget]() {
                // Reparent NetworkManager back to LoginWidget so it survives gw deletion
                auto* nm = loginWidget.network();
                nm->setParent(&loginWidget);
                // Reset login state + reconnect, then show
                loginWidget.resetForReconnect();
                loginWidget.show();
                gw->close();
                gw->deleteLater();
            });
        } else {
            QMessageBox::warning(nullptr, "登录失败", r["message"].toString());
        }
    });

    loginWidget.show();
    return app.exec();
}
