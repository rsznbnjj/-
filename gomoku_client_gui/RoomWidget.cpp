#include "RoomWidget.h"
#include "network/NetworkManager.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QPainter>
#include <QPainterPath>
#include <QMouseEvent>
#include <QSplitter>
#include <QDateTime>

RoomWidget::RoomWidget(NetworkManager* network, const QString& sessionId,
                       uint64_t roomId, QWidget* parent)
    : QWidget(parent), network_(network), sessionId_(sessionId), roomId_(roomId)
{
    setWindowFlags(Qt::Window | Qt::FramelessWindowHint | Qt::WindowMinimizeButtonHint);
    setAttribute(Qt::WA_TranslucentBackground);
    setFixedSize(750, 600);
    std::memset(board_, 0, sizeof(board_));
    setupUi(); applyQSS();
    connect(network_, &NetworkManager::packetReceived, this, &RoomWidget::onPacket);
    connect(readyBtn_, &QPushButton::clicked, this, &RoomWidget::sendReady);
    connect(leaveBtn_, &QPushButton::clicked, this, &RoomWidget::sendLeave);
    connect(sendBtn_, &QPushButton::clicked, this, [this]() {
        QString m = chatInput_->text().trimmed();
        if(m.isEmpty()) return;
        QJsonObject r; r["sessionId"]=sessionId_; r["roomId"]=(int)roomId_; r["message"]=m;
        QByteArray j=QJsonDocument(r).toJson(QJsonDocument::Compact);
        network_->sendPacket(2006, std::vector<uint8_t>(j.begin(), j.end()));
        chatInput_->clear();
    });
}

void RoomWidget::paintEvent(QPaintEvent*) {
    QPainter p(this); p.setRenderHint(QPainter::Antialiasing);
    p.setBrush(QColor(255,255,255)); p.setPen(Qt::NoPen);
    p.drawRoundedRect(rect(), 12, 12);
    // Board area: left 480px
    p.save(); p.translate(30, 60); paintBoard(p); p.restore();
}

void RoomWidget::paintBoard(QPainter& p) {
    int s=15, cell=28, m=20, bs=m*2+cell*(s-1);
    p.fillRect(0,0,bs,bs,QColor("#dcb35c"));
    p.setPen(QPen(QColor(139,90,43,150),1));
    for(int i=0;i<s;++i){int pos=m+i*cell;p.drawLine(m,pos,m+(s-1)*cell,pos);p.drawLine(pos,m,pos,m+(s-1)*cell);}
    p.setPen(QPen(QColor("#b98c36"),3));p.drawRect(m-2,m-2,(s-1)*cell+4,(s-1)*cell+4);
    int st[]={3,7,11};p.setBrush(QColor(139,90,43,200));p.setPen(Qt::NoPen);
    for(int sx:st)for(int sy:st)p.drawEllipse(QPointF(m+sx*cell,m+sy*cell),2.5,2.5);

    for(int x=0;x<s;++x)for(int y=0;y<s;++y){
        if(board_[x][y]==0)continue;
        int cx=m+x*cell,cy=m+y*cell,r=cell/2-1;
        QRadialGradient g(cx-r/3,cy-r/3,r);
        if(board_[x][y]==1){g.setColorAt(0,QColor("#6a6a6a"));g.setColorAt(0.6,QColor("#2a2a2a"));g.setColorAt(1,QColor("#111111"));}
        else{g.setColorAt(0,QColor("#ffffff"));g.setColorAt(0.7,QColor("#e8e8e8"));g.setColorAt(1,QColor("#c0c0c0"));}
        p.setBrush(g);p.setPen(QPen(QColor(0,0,0,40),1));p.drawEllipse(QPointF(cx,cy),r,r);
        if(x==lastX_&&y==lastY_){p.setPen(Qt::NoPen);p.setBrush(QColor(255,50,50));p.drawEllipse(QPointF(cx,cy),3,3);}
    }
    if(gameStarted_&&myTurn_){p.setPen(QColor("#34c759"));QFont f=p.font();f.setPointSize(12);p.setFont(f);
        p.drawText(QRect(m,bs+8,bs-m,20),Qt::AlignCenter,QStringLiteral("\u4f60\u7684\u56de\u5408"));}
}

void RoomWidget::mouseReleaseEvent(QMouseEvent* e) {
    if(!gameStarted_||!myTurn_)return;
    int cell=28,m=20,bx=(e->pos().x()-30-m+cell/2)/cell;
    int by=(e->pos().y()-60-m+cell/2)/cell;
    if(bx<0||bx>=15||by<0||by>=15||board_[bx][by]!=0)return;
    sendPlaceStone(bx,by);
}

void RoomWidget::setupUi() {
    auto* main = new QHBoxLayout(this);
    main->setContentsMargins(10,8,10,10);main->setSpacing(0);

    auto* left=new QVBoxLayout();left->setContentsMargins(16,12,8,12);left->setSpacing(8);
    titleLabel_=new QLabel(QStringLiteral("\u623f\u95f4 #%1").arg(roomId_));
    titleLabel_->setObjectName("RoomTitle");left->addWidget(titleLabel_);
    statusLabel_=new QLabel(QStringLiteral("\u7b49\u5f85\u5bf9\u624b\u52a0\u5165..."));
    statusLabel_->setObjectName("StatusLabel");statusLabel_->setWordWrap(true);left->addWidget(statusLabel_);
    opponentLabel_=new QLabel(QStringLiteral("\u5bf9\u624b: --"));
    opponentLabel_->setObjectName("OppLabel");left->addWidget(opponentLabel_);
    left->addStretch(1); // board area takes the space

    auto* right=new QWidget();right->setFixedWidth(220);auto* rl=new QVBoxLayout(right);
    rl->setContentsMargins(8,12,16,12);rl->setSpacing(8);

    auto* cl=new QLabel(QStringLiteral("\u623f\u95f4\u804a\u5929"));cl->setObjectName("PanelTitle");rl->addWidget(cl);
    chatView_=new QTextEdit();chatView_->setReadOnly(true);chatView_->setObjectName("ChatView");
    rl->addWidget(chatView_);
    auto* cr=new QHBoxLayout();chatInput_=new QLineEdit();chatInput_->setObjectName("ChatInput");
    chatInput_->setPlaceholderText(QStringLiteral("\u8f93\u5165\u6d88\u606f..."));cr->addWidget(chatInput_);
    sendBtn_=new QPushButton(QStringLiteral("\u53d1\u9001"));sendBtn_->setObjectName("SendBtn");cr->addWidget(sendBtn_);
    rl->addLayout(cr);
    rl->addSpacing(8);

    readyBtn_=new QPushButton(QStringLiteral("\u51c6\u5907\u5f00\u59cb"));readyBtn_->setObjectName("ReadyBtn");rl->addWidget(readyBtn_);
    leaveBtn_=new QPushButton(QStringLiteral("\u79bb\u5f00\u623f\u95f4"));leaveBtn_->setObjectName("LeaveBtn");
    connect(leaveBtn_,&QPushButton::clicked,this,[this](){sendLeave();emit backToLobby();close();});rl->addWidget(leaveBtn_);

    main->addLayout(left);main->addWidget(right);
}

void RoomWidget::applyQSS() {
    setStyleSheet(R"(
        * { font-family: "Segoe UI", "Microsoft YaHei", sans-serif; }
        QLabel#RoomTitle { font-size:18px;font-weight:700;color:#1D1D1F; }
        QLabel#StatusLabel { font-size:13px;color:#8E8E93; }
        QLabel#OppLabel { font-size:14px;font-weight:600;color:#1D1D1F; }
        QLabel#PanelTitle { font-size:14px;font-weight:700;color:#1D1D1F; }
        QTextEdit#ChatView { background:#f5f5f7;border:1px solid #E5E5EA;border-radius:6px;padding:8px;font-size:12px;color:#333; }
        QLineEdit#ChatInput { border:1px solid #D1D1D6;border-radius:6px;padding:6px 10px;font-size:12px; }
        QLineEdit#ChatInput:focus { border-color:#007AFF; }
        QPushButton#SendBtn { background:#007AFF;color:#fff;border:none;border-radius:6px;padding:6px 12px;font-size:12px; }
        QPushButton#SendBtn:hover { background:#0062CC; }
        QPushButton#ReadyBtn { background:#34c759;color:#fff;border:none;border-radius:6px;padding:8px;font-size:14px;font-weight:700; }
        QPushButton#ReadyBtn:hover { background:#30b14f; }
        QPushButton#ReadyBtn:disabled { background:#ccc; }
        QPushButton#LeaveBtn { background:transparent;color:#ff3b30;border:1px solid #ff3b30;border-radius:6px;padding:8px;font-size:13px; }
        QPushButton#LeaveBtn:hover { background:rgba(255,59,48,0.1); }
    )");
}

void RoomWidget::sendPlaceStone(int x, int y) {
    QJsonObject r;r["sessionId"]=sessionId_;r["roomId"]=(int)roomId_;r["x"]=x;r["y"]=y;
    QByteArray j=QJsonDocument(r).toJson(QJsonDocument::Compact);
    network_->sendPacket(3008, std::vector<uint8_t>(j.begin(), j.end()));
}
void RoomWidget::sendReady() {
    QJsonObject r;r["sessionId"]=sessionId_;r["roomId"]=(int)roomId_;
    QByteArray j=QJsonDocument(r).toJson(QJsonDocument::Compact);
    network_->sendPacket(3005, std::vector<uint8_t>(j.begin(), j.end()));
    readyBtn_->setEnabled(false);readyBtn_->setText(QStringLiteral("\u5df2\u51c6\u5907"));
}
void RoomWidget::sendLeave() {
    QJsonObject r;r["sessionId"]=sessionId_;r["roomId"]=(int)roomId_;
    QByteArray j=QJsonDocument(r).toJson(QJsonDocument::Compact);
    network_->sendPacket(3004, std::vector<uint8_t>(j.begin(), j.end()));
}
void RoomWidget::placeStone(int x, int y, int color) {
    board_[x][y]=color;lastX_=x;lastY_=y;update();
}
void RoomWidget::startGame(uint64_t blackUid, uint64_t whiteUid) {
    blackUid_=blackUid;whiteUid_=whiteUid;gameStarted_=true;
    myColor_=(myUid_==blackUid)?1:2;
    myTurn_=(myColor_==1);
    statusLabel_->setText(myTurn_?QStringLiteral("\u4f60\u5148\u624b\uff0c\u8bf7\u843d\u5b50"):QStringLiteral("\u5bf9\u624b\u5148\u624b\uff0c\u7b49\u5f85\u4e2d..."));
    readyBtn_->setVisible(false);update();
}

void RoomWidget::onPacket(quint16 cmdId, const QByteArray& body) {
    auto d=QJsonDocument::fromJson(body);auto o=d.object();
    if(cmdId==3002){ // JOIN_ROOM response
        if(o["code"].toInt()==0){myUid_=0;statusLabel_->setText(QStringLiteral("\u52a0\u5165\u6210\u529f\uff0c\u7b49\u5f85\u5f00\u59cb..."));}
        else{appendChat("System",o["message"].toString());}
    }else if(cmdId==3005){ // READY response
    }else if(cmdId==3007){ // GAME_START_NOTIFY
        startGame(o["blackUid"].toInt(),o["whiteUid"].toInt());
        appendChat("System",QStringLiteral("\u6e38\u620f\u5f00\u59cb\uff01"));
    }else if(cmdId==3009){ // PLACE_STONE_NOTIFY
        if(o["roomId"].toInt()!=(int)roomId_)return;
        placeStone(o["x"].toInt(),o["y"].toInt(),o["color"].toInt());
        if(o["currentTurn"].toInt()==myUid_){myTurn_=true;statusLabel_->setText(QStringLiteral("\u4f60\u7684\u56de\u5408"));}
        else{myTurn_=false;statusLabel_->setText(QStringLiteral("\u7b49\u5f85\u5bf9\u624b..."));}
    }else if(cmdId==3016){ // GAME_OVER_NOTIFY
        if(o["roomId"].toInt()!=(int)roomId_)return;
        bool iWon=o["winner"].toInt()==myUid_;
        statusLabel_->setText(iWon?QStringLiteral("\U0001f389 \u4f60\u8d62\u4e86\uff01"):QStringLiteral("\U0001f4aa \u5bf9\u624b\u80dc\u5229"));
        gameStarted_=false;myTurn_=false;update();
    }
}
void RoomWidget::appendChat(const QString& u, const QString& m) {
    chatView_->append(QString("[%1] %2: %3").arg(QDateTime::currentDateTime().toString("HH:mm:ss"),u,m));
}
