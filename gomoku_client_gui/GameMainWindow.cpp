#include "GameMainWindow.h"
#include "ChangePasswordDialog.h"
#include "network/NetworkManager.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>

GameMainWindow::GameMainWindow(NetworkManager* network, QWidget* parent)
    : QMainWindow(parent), network_(network)
{
    setupUi();
    setWindowTitle("五子棋在线对战");
    resize(800, 600);
    setMinimumSize(640, 480);
    setStyleSheet("GameMainWindow { background-color: #F7F9FA; }");
}

void GameMainWindow::setupUi() {
    QWidget* central = new QWidget(this);
    QVBoxLayout* mainLayout = new QVBoxLayout(central);

    QHBoxLayout* topBar = new QHBoxLayout();

    welcomeLabel_ = new QLabel("欢迎：--");
    welcomeLabel_->setStyleSheet("font-size: 18px; font-weight: bold; color: #333333; padding: 8px 0;");
    topBar->addWidget(welcomeLabel_);

    userDetailLabel_ = new QLabel("");
    userDetailLabel_->setStyleSheet("font-size: 12px; color: #888888; padding: 8px 0;");
    topBar->addWidget(userDetailLabel_);

    topBar->addStretch();

    changePwdBtn_ = new QPushButton("修改密码");
    changePwdBtn_->setStyleSheet(
        "QPushButton { background: #1890FF; color: white; border-radius: 4px; padding: 6px 14px; }"
        "QPushButton:hover { background: #40A9FF; }");
    connect(changePwdBtn_, &QPushButton::clicked, this, &GameMainWindow::onChangePassword);
    topBar->addWidget(changePwdBtn_);

    logoutBtn_ = new QPushButton("退出登录");
    logoutBtn_->setStyleSheet(
        "QPushButton { background: #FF4D4F; color: white; border-radius: 4px; padding: 6px 14px; }"
        "QPushButton:hover { background: #FF7875; }");
    connect(logoutBtn_, &QPushButton::clicked, this, [this]() {
        // Send logout packet to server
        QJsonObject req;
        req["sessionId"] = sessionId_;
        QByteArray j = QJsonDocument(req).toJson(QJsonDocument::Compact);
        network_->sendPacket(1007, std::vector<uint8_t>(j.begin(), j.end()));
        // Return to login screen (parent main.cpp handles showing LoginWidget)
        emit logoutRequested();
    });
    topBar->addWidget(logoutBtn_);

    mainLayout->addLayout(topBar);

    logView_ = new QTextEdit();
    logView_->setReadOnly(true);
    logView_->setFont(QFont("Consolas", 9));
    logView_->setStyleSheet("QTextEdit { background: #FFFFFF; border: 1px solid #E8E8E8; border-radius: 4px; }");
    mainLayout->addWidget(logView_);

    setCentralWidget(central);

    connect(network_, &NetworkManager::errorOccurred, this, [this](const QString& err) {
        logView_->append(QString("[%1] 错误: %2")
            .arg(QDateTime::currentDateTime().toString("HH:mm:ss")).arg(err));
    });
}

void GameMainWindow::setCurrentUser(const QString& username, const QString& userInfo,
                                     const QString& sessionId) {
    sessionId_ = sessionId;
    welcomeLabel_->setText(QString("欢迎：%1").arg(username));
    userDetailLabel_->setText(userInfo);
    logView_->append(QString("[%1] 登录成功！欢迎 %2")
        .arg(QDateTime::currentDateTime().toString("HH:mm:ss")).arg(username));
}

void GameMainWindow::onChangePassword() {
    ChangePasswordDialog dlg(network_, sessionId_, this);
    dlg.exec();
}
