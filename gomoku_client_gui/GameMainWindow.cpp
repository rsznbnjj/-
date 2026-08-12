#include "GameMainWindow.h"
#include "LobbyWidget.h"
#include "CreateRoomDialog.h"
#include "RoomWidget.h"
#include "network/NetworkManager.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QPainterPath>
#include <QMouseEvent>
#include <QScreen>
#include <QApplication>
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <dwmapi.h>

static void enableFramelessShadow(HWND hwnd) {
    const MARGINS shadow = {1, 1, 1, 1};
    DwmExtendFrameIntoClientArea(hwnd, &shadow);
}

GameMainWindow::GameMainWindow(NetworkManager* network, QWidget* parent)
    : QMainWindow(parent), network_(network)
{
    setWindowFlags(Qt::FramelessWindowHint | Qt::WindowMinimizeButtonHint | Qt::WindowMaximizeButtonHint);
    setAttribute(Qt::WA_TranslucentBackground);
    QRect screen = QApplication::primaryScreen()->availableGeometry();
    resize(screen.width()/2, screen.height()/2);
    setMinimumSize(680, 480);
    setupUi(); applyQSS();
    enableFramelessShadow(reinterpret_cast<HWND>(winId()));
}

void GameMainWindow::paintEvent(QPaintEvent*) {
    QPainter p(this); p.setRenderHint(QPainter::Antialiasing);
    int w=width(),h=height(),r=12,m=10;
    p.setPen(QPen(QColor(0,0,0,8),1));p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(QRectF(m-3,m+12,w-2*m+6,h-2*m-12),r,r);
    p.drawRoundedRect(QRectF(m-2,m+10,w-2*m+4,h-2*m-10),r,r);
    p.drawRoundedRect(QRectF(m-1,m+8,w-2*m+2,h-2*m-8),r,r);
    p.setPen(QPen(QColor(0,0,0,18),1));p.drawRoundedRect(QRectF(m,m+6,w-2*m,h-2*m-6),r,r);
    p.setPen(QPen(QColor(0,0,0,32),1));p.drawRoundedRect(QRectF(m,m+4,w-2*m,h-2*m-4),r,r);
    p.setPen(QPen(QColor(0,0,0,50),1));p.drawRoundedRect(QRectF(m,m+3,w-2*m,h-2*m-3),r,r);
    QPainterPath cp;cp.addRoundedRect(QRectF(m,m,w-2*m,h-2*m),r,r);
    p.setPen(QPen(QColor(0,0,0,20),1));p.setBrush(QColor(255,255,255,248));p.drawPath(cp);
}

bool GameMainWindow::nativeEvent(const QByteArray& eventType, void* message, long* result) {
    MSG* msg=static_cast<MSG*>(message);
    if(msg->message==WM_NCHITTEST){*result=0;const LONG bw=10;RECT wr;GetWindowRect(msg->hwnd,&wr);
        int x=GET_X_LPARAM(msg->lParam),y=GET_Y_LPARAM(msg->lParam);
        if(y>=wr.top&&y<wr.top+36){if(x<wr.right-140){*result=HTCAPTION;return true;}}
        bool l=x<wr.left+bw,r=x>=wr.right-bw,t=y<wr.top+bw,b=y>=wr.bottom-bw;
        if(t&&l)*result=HTTOPLEFT;else if(t&&r)*result=HTTOPRIGHT;
        else if(b&&l)*result=HTBOTTOMLEFT;else if(b&&r)*result=HTBOTTOMRIGHT;
        else if(t)*result=HTTOP;else if(b)*result=HTBOTTOM;
        else if(l)*result=HTLEFT;else if(r)*result=HTRIGHT;else *result=HTCLIENT;
        return true;
    }return QMainWindow::nativeEvent(eventType,message,result);
}

void GameMainWindow::setupUi() {
    QWidget* central=new QWidget(this);central->setObjectName("centralWidget");setCentralWidget(central);
    QVBoxLayout* mainLayout=new QVBoxLayout(central);
    mainLayout->setContentsMargins(10,8,10,10);mainLayout->setSpacing(0);

    auto* titleBar=new QWidget();titleBar->setObjectName("TitleBar");titleBar->setFixedHeight(36);
    auto* tb=new QHBoxLayout(titleBar);tb->setContentsMargins(12,0,8,0);tb->setSpacing(4);
    welcomeLabel_=new QLabel(QStringLiteral("\u6b22\u8fce\uff1a--"));welcomeLabel_->setObjectName("TitleText");tb->addWidget(welcomeLabel_);
    userDetailLabel_=new QLabel("");userDetailLabel_->setObjectName("TitleSubText");tb->addWidget(userDetailLabel_);
    tb->addStretch();
    minBtn_=new QPushButton();minBtn_->setObjectName("BtnMin");connect(minBtn_,&QPushButton::clicked,this,&QMainWindow::showMinimized);tb->addWidget(minBtn_);
    maxBtn_=new QPushButton();maxBtn_->setObjectName("BtnMax");connect(maxBtn_,&QPushButton::clicked,this,[this](){isMaximized()?showNormal():showMaximized();});tb->addWidget(maxBtn_);
    closeBtn_=new QPushButton();closeBtn_->setObjectName("BtnClose");connect(closeBtn_,&QPushButton::clicked,this,&QMainWindow::close);tb->addWidget(closeBtn_);
    mainLayout->addWidget(titleBar);
}

void GameMainWindow::applyQSS() {
    setStyleSheet(R"(
        * { font-family: -apple-system, "Segoe UI", "Microsoft YaHei", sans-serif; }
        QWidget#centralWidget { background-color: transparent; }
        QWidget#TitleBar { background: transparent; border-bottom: 1px solid rgba(0,0,0,0.06); }
        QLabel#TitleText { font-size: 16px; font-weight: 600; color: #1D1D1F; padding: 0 4px; }
        QLabel#TitleSubText { font-size: 11px; color: #8E8E93; padding: 0 4px; }
        QPushButton#BtnClose, QPushButton#BtnMin, QPushButton#BtnMax { border-radius:6px;min-width:14px;max-width:14px;min-height:14px;max-height:14px;border:1px solid rgba(0,0,0,0.08); }
        QPushButton#BtnClose { background-color:#FF5F56; } QPushButton#BtnClose:hover { background-color:#FF3B30; }
        QPushButton#BtnMin { background-color:#FFBD2E; } QPushButton#BtnMin:hover { background-color:#FF9F0A; }
        QPushButton#BtnMax { background-color:#28C840; } QPushButton#BtnMax:hover { background-color:#1DB830; }
    )");
}

void GameMainWindow::setCurrentUser(const QString& username, const QString& userInfo, const QString& sessionId) {
    sessionId_ = sessionId;
    welcomeLabel_->setText(QString("\u6b22\u8fce\uff1a%1").arg(username));
    userDetailLabel_->setText(userInfo);
    QJsonDocument doc = QJsonDocument::fromJson(userInfo.toUtf8());
    QJsonObject userObj = doc.object();

    if (!lobby_) {
        lobby_ = new LobbyWidget(network_, this);
        lobby_->setSessionInfo(sessionId, userObj);
        QVBoxLayout* ml = qobject_cast<QVBoxLayout*>(centralWidget()->layout());
        if (ml) ml->addWidget(lobby_);

        connect(lobby_, &LobbyWidget::logoutRequested, this, [this]() { emit logoutRequested(); });
        connect(lobby_, &LobbyWidget::createRoomRequested, this, [this]() {
            CreateRoomDialog dlg(network_, sessionId_, this);
            if (dlg.exec() == QDialog::Accepted) lobby_->refreshRoomList();
        });
        connect(lobby_, &LobbyWidget::joinRoomRequested, this, [this](uint64_t roomId) {
            auto* room = new RoomWidget(network_, sessionId_, roomId);
            room->setAttribute(Qt::WA_DeleteOnClose);
            connect(room, &RoomWidget::backToLobby, this, [this]() { lobby_->refreshRoomList(); });
            QJsonObject req; req["sessionId"] = sessionId_; req["roomId"] = (int)roomId;
            QByteArray j = QJsonDocument(req).toJson(QJsonDocument::Compact);
            network_->sendPacket(3002, std::vector<uint8_t>(j.begin(), j.end()));
            room->show();
        });
    }
}
