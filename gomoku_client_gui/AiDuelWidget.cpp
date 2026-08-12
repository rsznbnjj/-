#include "AiDuelWidget.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPainter>
#include <QPainterPath>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <algorithm>

AiDuelWidget::AiDuelWidget(QWidget* parent) : QWidget(parent) {
    std::srand(std::time(nullptr));
    setWindowFlags(Qt::Window | Qt::FramelessWindowHint | Qt::WindowMinimizeButtonHint);
    setAttribute(Qt::WA_TranslucentBackground);
    resize(boardSizePx() + 240, boardSizePx() + 50);

    board_.resize(BOARD_SIZE, std::vector<Player>(BOARD_SIZE, None));
    setupUi();
    applyQSS();

    aiTimer_ = new QTimer(this);
    aiTimer_->setSingleShot(true);
    connect(aiTimer_, &QTimer::timeout, this, &AiDuelWidget::aiMove);
}

// ═══ Window frame ═══

void AiDuelWidget::paintEvent(QPaintEvent*) {
    QPainter p(this); p.setRenderHint(QPainter::Antialiasing);
    p.setBrush(QColor(255,255,255)); p.setPen(Qt::NoPen);
    p.drawRoundedRect(rect(), 12, 12);
}
void AiDuelWidget::mousePressEvent(QMouseEvent* e) {
    if(e->button()==Qt::LeftButton && e->pos().y()<=36){
        dragPosition_=e->globalPos()-frameGeometry().topLeft();e->accept();
    }
    QWidget::mousePressEvent(e);
}
void AiDuelWidget::mouseMoveEvent(QMouseEvent* e) {
    if(e->buttons()&Qt::LeftButton){move(e->globalPos()-dragPosition_);e->accept();}
}

// ═══ UI ═══

void AiDuelWidget::setupUi() {
    auto* main = new QVBoxLayout(this);
    main->setContentsMargins(10, 8, 10, 10);
    main->setSpacing(0);

    // Title bar
    auto* titleBar = new QWidget();
    titleBar->setObjectName("TitleBar"); titleBar->setFixedHeight(36);
    auto* tb = new QHBoxLayout(titleBar);
    tb->setContentsMargins(16,0,12,0); tb->setSpacing(4);
    auto* tl = new QLabel(QStringLiteral("\U0001f3ae \u4eba\u673a\u5bf9\u6218 \u00b7 Gomoku AI"));
    tl->setObjectName("TitleText"); tb->addWidget(tl); tb->addStretch();

    minBtn_ = new QPushButton(); minBtn_->setObjectName("BtnMin");
    connect(minBtn_,&QPushButton::clicked,this,&QWidget::showMinimized); tb->addWidget(minBtn_);

    closeBtn_ = new QPushButton(); closeBtn_->setObjectName("BtnClose");
    connect(closeBtn_,&QPushButton::clicked,this,[this](){emit backToLobby();close();}); tb->addWidget(closeBtn_);
    main->addWidget(titleBar);

    // Content
    auto* content = new QHBoxLayout(); content->setSpacing(0);
    boardArea_ = new BoardArea(this, nullptr); content->addWidget(boardArea_);

    // Panel
    auto* panel = new QWidget(); panel->setObjectName("ControlPanel"); panel->setFixedWidth(200);
    auto* pl = new QVBoxLayout(panel); pl->setContentsMargins(20,20,20,20); pl->setSpacing(14);

    statusLabel_ = new QLabel(QStringLiteral("\u8bf7\u9009\u62e9\u96be\u5ea6\u548c\u5148\u624b"));
    statusLabel_->setObjectName("StatusLabel"); statusLabel_->setWordWrap(true); pl->addWidget(statusLabel_);

    pl->addSpacing(6);
    auto* dl = new QLabel(QStringLiteral("\u96be\u5ea6")); dl->setObjectName("ControlLabel"); pl->addWidget(dl);
    difficultyCombo_ = new QComboBox();
    difficultyCombo_->addItems({QStringLiteral("\u521d\u7ea7"),QStringLiteral("\u4e2d\u7ea7"),QStringLiteral("\u9ad8\u7ea7")});
    difficultyCombo_->setCurrentIndex(1); pl->addWidget(difficultyCombo_);

    auto* cl = new QLabel(QStringLiteral("\u5148\u624b\u9009\u62e9")); cl->setObjectName("ControlLabel"); pl->addWidget(cl);
    colorCombo_ = new QComboBox();
    colorCombo_->addItems({QStringLiteral("\u6267\u9ed1\u5148\u884c \u25cf"),QStringLiteral("\u6267\u767d\u540e\u624b \u25cb")});
    pl->addWidget(colorCombo_);

    pl->addSpacing(6);
    startBtn_ = new QPushButton(QStringLiteral("\u5f00\u59cb\u5bf9\u5f08")); startBtn_->setObjectName("StartBtn");
    connect(startBtn_,&QPushButton::clicked,this,&AiDuelWidget::startGame); pl->addWidget(startBtn_);

    undoBtn_ = new QPushButton(QStringLiteral("\u6094\u68cb")); undoBtn_->setObjectName("UndoBtn"); undoBtn_->setEnabled(false);
    connect(undoBtn_,&QPushButton::clicked,this,[this](){
        if(state_!=Playing)return;
        int toUndo = 2;
        if((int)history_.size()<toUndo) toUndo = (int)history_.size();
        for(int i=0;i<toUndo;++i){auto m=history_.back();history_.pop_back();board_[m.x][m.y]=None;}
        lastX_=history_.empty()?-1:history_.back().x; lastY_=history_.empty()?-1:history_.back().y;
        currentPlayer_=humanColor_; if(boardArea_)boardArea_->update();
    });
    pl->addWidget(undoBtn_);
    pl->addStretch();

    backBtn_ = new QPushButton(QStringLiteral("\u8fd4\u56de\u5927\u5385")); backBtn_->setObjectName("BackBtn");
    connect(backBtn_,&QPushButton::clicked,this,[this](){emit backToLobby();close();}); pl->addWidget(backBtn_);

    content->addWidget(panel);
    main->addLayout(content);
}

void AiDuelWidget::applyQSS() {
    setStyleSheet(R"(
        * { font-family: "Segoe UI", "Microsoft YaHei", sans-serif; }
        QWidget#TitleBar { background: transparent; }
        QLabel#TitleText { font-size: 16px; font-weight: 600; color: #1D1D1F; padding: 0 4px; }
        QPushButton#BtnClose,QPushButton#BtnMin { border-radius:11px;min-width:22px;max-width:22px;min-height:22px;max-height:22px;border:1px solid rgba(0,0,0,0.06); }
        QPushButton#BtnClose { background-color:#FF5F56; } QPushButton#BtnClose:hover { background-color:#FF3B30; }
        QPushButton#BtnMin { background-color:#FFBD2E; } QPushButton#BtnMin:hover { background-color:#FF9F0A; }
        QWidget#ControlPanel { background-color: #1e1e24; }
        QLabel#StatusLabel { font-size:13px;color:#a4a4b2; }
        QLabel#ControlLabel { font-size:12px;font-weight:600;color:#6e6e80; }
        QComboBox { background-color:#2e2e3e;color:#dfdfe6;border:1px solid #3d3d52;border-radius:6px;padding:6px 12px;font-size:13px; }
        QComboBox:hover { border-color:#4c4c66; } QComboBox::drop-down { border:none; }
        QComboBox QAbstractItemView { background-color:#2e2e3e;color:#dfdfe6;selection-background-color:#4CAF50;border:1px solid #3d3d52;outline:none; }
        QPushButton#StartBtn { background-color:#34c759;color:#fff;border:none;border-radius:8px;padding:10px;font-size:14px;font-weight:700; }
        QPushButton#StartBtn:hover { background-color:#30b14f; } QPushButton#StartBtn:disabled { background-color:#555;color:#888; }
        QPushButton#UndoBtn { background-color:#2e2e3e;color:#dfdfe6;border:1px solid #3d3d52;border-radius:8px;padding:8px;font-size:13px;font-weight:600; }
        QPushButton#UndoBtn:hover { background-color:#38384c; } QPushButton#UndoBtn:disabled { color:#555;border-color:#333; }
        QPushButton#BackBtn { background-color:transparent;color:#ff3b30;border:1px solid #ff3b30;border-radius:8px;padding:8px;font-size:13px;font-weight:600; }
        QPushButton#BackBtn:hover { background-color:rgba(255,59,48,0.1); }
    )");
}

// ═══ Board painting ═══

void AiDuelWidget::paintBoard(QWidget* target) {
    QPainter p(target); p.setRenderHint(QPainter::Antialiasing);
    int sz = boardSizePx(), bl = MARGIN, bt = MARGIN;

    p.fillRect(0, 0, sz, sz, QColor("#dcb35c"));
    p.setPen(QPen(QColor(139,90,43,150), 1));
    for(int i=0;i<BOARD_SIZE;++i){
        int pos = MARGIN + i*CELL_SIZE;
        p.drawLine(bl, pos, bl+(BOARD_SIZE-1)*CELL_SIZE, pos);
        p.drawLine(pos, bt, pos, bt+(BOARD_SIZE-1)*CELL_SIZE);
    }
    p.setPen(QPen(QColor("#b98c36"),3));
    int bs=(BOARD_SIZE-1)*CELL_SIZE;
    p.drawRect(bl-2,bt-2,bs+4,bs+4);

    int stars[]={3,9,15}; p.setBrush(QColor(139,90,43,200)); p.setPen(Qt::NoPen);
    for(int sx:stars)for(int sy:stars)p.drawEllipse(QPointF(MARGIN+sx*CELL_SIZE,MARGIN+sy*CELL_SIZE),3.5,3.5);

    for(int x=0;x<BOARD_SIZE;++x)for(int y=0;y<BOARD_SIZE;++y){
        if(board_[x][y]==None)continue;
        int cx=MARGIN+x*CELL_SIZE,cy=MARGIN+y*CELL_SIZE,r=CELL_SIZE/2-1;
        QRadialGradient g(cx-r/3,cy-r/3,r);
        if(board_[x][y]==Black){g.setColorAt(0,QColor("#6a6a6a"));g.setColorAt(0.6,QColor("#2a2a2a"));g.setColorAt(1,QColor("#111111"));}
        else{g.setColorAt(0,QColor("#ffffff"));g.setColorAt(0.7,QColor("#e8e8e8"));g.setColorAt(1,QColor("#c0c0c0"));}
        p.setBrush(g);p.setPen(QPen(QColor(0,0,0,40),1));p.drawEllipse(QPointF(cx,cy),r,r);
        if(x==lastX_&&y==lastY_){p.setPen(Qt::NoPen);p.setBrush(QColor(255,50,50));p.drawEllipse(QPointF(cx,cy),3,3);}
    }

    if(state_==BlackWins||state_==WhiteWins||state_==Draw){
        p.fillRect(bl,bt,bs,bs,QColor(255,255,255,60));
        p.setPen(QColor("#1e1e24"));QFont f=p.font();f.setPointSize(22);f.setBold(true);p.setFont(f);
        QString m=state_==BlackWins?QStringLiteral("\u9ed1\u65b9\u80dc\uff01"):state_==WhiteWins?QStringLiteral("\u767d\u65b9\u80dc\uff01"):QStringLiteral("\u5e73\u5c40\uff01");
        p.drawText(QRect(bl,bt,bs,bs),Qt::AlignCenter,m);
    }
    if(state_==Playing&&currentPlayer_==aiColor_){
        p.setPen(QColor("#34c759"));QFont f=p.font();f.setPointSize(12);p.setFont(f);
        p.drawText(QRect(bl,bt-30,bs,24),Qt::AlignCenter,QStringLiteral("AI\u601d\u8003\u4e2d..."));
    }
}

// ═══ Game logic ═══

void AiDuelWidget::startGame() {
    difficulty_=Difficulty(difficultyCombo_->currentIndex());
    humanColor_=colorCombo_->currentIndex()==0?Black:White;
    aiColor_=humanColor_==Black?White:Black;
    board_.assign(BOARD_SIZE,std::vector<Player>(BOARD_SIZE,None));
    currentPlayer_=Black;state_=Playing;lastX_=lastY_=-1;history_.clear();
    startBtn_->setEnabled(false);undoBtn_->setEnabled(true);
    statusLabel_->setText(QStringLiteral("\u5bf9\u5f08\u4e2d..."));if(boardArea_)boardArea_->update();
    if(aiColor_==Black){int c=BOARD_SIZE/2;placeStone(c,c,Black);}
}

void AiDuelWidget::placeStone(int x,int y,Player p){
    board_[x][y]=p;lastX_=x;lastY_=y;history_.push_back({x,y});
    if(checkWin(x,y,p)){
        state_=(p==Black)?BlackWins:WhiteWins;
        statusLabel_->setText(p==humanColor_?QStringLiteral("\U0001f389 \u4f60\u8d62\u4e86\uff01"):QStringLiteral("\U0001f4aa AI\u80dc\u5229\uff01"));
        undoBtn_->setEnabled(false);startBtn_->setEnabled(true);startBtn_->setText(QStringLiteral("\u518d\u6765\u4e00\u5c40"));
        disconnect(startBtn_,nullptr,nullptr,nullptr);connect(startBtn_,&QPushButton::clicked,this,&AiDuelWidget::startGame);
        if(boardArea_)boardArea_->update();return;
    }
    bool full=true;
    for(auto&rw:board_)for(auto c:rw)if(c==None){full=false;break;}
    if(full){state_=Draw;statusLabel_->setText(QStringLiteral("\u5e73\u5c40\uff01"));if(boardArea_)boardArea_->update();return;}
    currentPlayer_=(p==Black)?White:Black;if(boardArea_)boardArea_->update();
    if(state_==Playing&&currentPlayer_==aiColor_)aiTimer_->start(200);
}

void AiDuelWidget::boardClicked(QPoint pos){
    if(state_!=Playing||currentPlayer_!=humanColor_)return;
    int bx=(pos.x()-MARGIN+CELL_SIZE/2)/CELL_SIZE;
    int by=(pos.y()-MARGIN+CELL_SIZE/2)/CELL_SIZE;
    if(!isValidPos(bx,by)||board_[bx][by]!=None)return;
    placeStone(bx,by,humanColor_);
}

bool AiDuelWidget::isValidPos(int x,int y)const{return x>=0&&x<BOARD_SIZE&&y>=0&&y<BOARD_SIZE;}

// ═══ AI Engine ═══

int AiDuelWidget::getDirectionScore(int x,int y,Player color,int dx,int dy){
    int cnt=1,oe=0;
    for(int i=x+dx,j=y+dy;i>=0&&i<BOARD_SIZE&&j>=0&&j<BOARD_SIZE;i+=dx,j+=dy){
        if(board_[i][j]==color)cnt++;else if(board_[i][j]==None){oe++;break;}else break;
    }
    for(int i=x-dx,j=y-dy;i>=0&&i<BOARD_SIZE&&j>=0&&j<BOARD_SIZE;i-=dx,j-=dy){
        if(board_[i][j]==color)cnt++;else if(board_[i][j]==None){oe++;break;}else break;
    }
    if(cnt>=5)return 1000000;
    if(cnt==4)return oe==2?50000:oe==1?10000:0;
    if(cnt==3)return oe==2?10000:oe==1?1000:0;
    if(cnt==2)return oe==2?1000:oe==1?100:0;
    if(cnt==1)return oe==2?10:oe==1?1:0;
    return 0;
}
int AiDuelWidget::evaluateCell(int x,int y,Player color){
    return getDirectionScore(x,y,color,1,0)+getDirectionScore(x,y,color,0,1)+
           getDirectionScore(x,y,color,1,1)+getDirectionScore(x,y,color,1,-1);
}

AiDuelWidget::Move AiDuelWidget::getBestMove(Player aiColor){
    if(difficulty_==Beginner)return getRandomNearbyMove();
    if(difficulty_==Advanced)return getMinimaxMove(aiColor,2);
    Player hc=aiColor==Black?White:Black;
    int maxS=-1;std::vector<Move> best;
    for(int x=0;x<BOARD_SIZE;++x)for(int y=0;y<BOARD_SIZE;++y){
        if(board_[x][y]!=None)continue;
        int at=evaluateCell(x,y,aiColor),df=evaluateCell(x,y,hc),tot=at+df;
        if(at>=1000000)tot+=2000000;else if(df>=1000000)tot+=1000000;
        else if(at>=50000)tot+=500000;else if(df>=50000)tot+=200000;
        tot+=rand()%6;
        if(tot>maxS){maxS=tot;best={{x,y}};}else if(tot==maxS)best.push_back({x,y});
    }
    return best.empty()?Move{BOARD_SIZE/2,BOARD_SIZE/2}:best[rand()%best.size()];
}
AiDuelWidget::Move AiDuelWidget::getRandomNearbyMove(){
    std::vector<Move> cand;
    for(int x=0;x<BOARD_SIZE;++x)for(int y=0;y<BOARD_SIZE;++y)
        if(board_[x][y]!=None)for(int dx=-2;dx<=2;++dx)for(int dy=-2;dy<=2;++dy){
            int nx=x+dx,ny=y+dy;
            if(isValidPos(nx,ny)&&board_[nx][ny]==None)cand.push_back({nx,ny});
        }
    if(cand.empty())return{BOARD_SIZE/2,BOARD_SIZE/2};
    return cand[rand()%cand.size()];
}
int AiDuelWidget::minimax(int depth,bool isMax,Player aiColor,int alpha,int beta){
    Player hc=aiColor==Black?White:Black;
    if(depth==0){int sc=0;
        for(int x=0;x<BOARD_SIZE;++x)for(int y=0;y<BOARD_SIZE;++y){
            if(board_[x][y]==aiColor)sc+=evaluateCell(x,y,aiColor);
            else if(board_[x][y]==hc)sc-=evaluateCell(x,y,hc);
        }return sc;
    }
    if(isMax){int best=-99999999;
        for(int x=0;x<BOARD_SIZE;++x)for(int y=0;y<BOARD_SIZE;++y){
            if(board_[x][y]!=None)continue;board_[x][y]=aiColor;
            if(checkWin(x,y,aiColor)){board_[x][y]=None;return 9999999;}
            best=std::max(best,minimax(depth-1,false,aiColor,alpha,beta));board_[x][y]=None;
            alpha=std::max(alpha,best);if(beta<=alpha)break;
        }return best;
    }else{int best=99999999;
        for(int x=0;x<BOARD_SIZE;++x)for(int y=0;y<BOARD_SIZE;++y){
            if(board_[x][y]!=None)continue;board_[x][y]=hc;
            if(checkWin(x,y,hc)){board_[x][y]=None;return -9999999;}
            best=std::min(best,minimax(depth-1,true,aiColor,alpha,beta));board_[x][y]=None;
            beta=std::min(beta,best);if(beta<=alpha)break;
        }return best;
    }
}
AiDuelWidget::Move AiDuelWidget::getMinimaxMove(Player aiColor,int depth){
    bool near[BOARD_SIZE][BOARD_SIZE]={};
    for(int x=0;x<BOARD_SIZE;++x)for(int y=0;y<BOARD_SIZE;++y)
        if(board_[x][y]!=None)for(int dx=-2;dx<=2;++dx)for(int dy=-2;dy<=2;++dy){
            int nx=x+dx,ny=y+dy;if(isValidPos(nx,ny))near[nx][ny]=true;
        }
    if(history_.empty())return{BOARD_SIZE/2,BOARD_SIZE/2};
    if(history_.size()==1){auto&m=history_[0];return{std::max(0,std::min(BOARD_SIZE-1,m.x+(rand()%3-1))),std::max(0,std::min(BOARD_SIZE-1,m.y+(rand()%3-1)))};}
    int bs=-99999999;Move best={-1,-1};
    for(int x=0;x<BOARD_SIZE;++x)for(int y=0;y<BOARD_SIZE;++y){
        if(board_[x][y]!=None||!near[x][y])continue;
        board_[x][y]=aiColor;int sc=minimax(depth-1,false,aiColor,-99999999,99999999);board_[x][y]=None;
        if(sc>bs){bs=sc;best={x,y};}
    }if(best.x<0)return getBestMove(aiColor);return best;
}
bool AiDuelWidget::checkWin(int x,int y,Player color){
    int d[4][2]={{1,0},{0,1},{1,1},{1,-1}};
    for(auto&dd:d){int cnt=1;
        for(int i=x+dd[0],j=y+dd[1];isValidPos(i,j)&&board_[i][j]==color;i+=dd[0],j+=dd[1])cnt++;
        for(int i=x-dd[0],j=y-dd[1];isValidPos(i,j)&&board_[i][j]==color;i-=dd[0],j-=dd[1])cnt++;
        if(cnt>=5)return true;
    }return false;
}
void AiDuelWidget::aiMove(){
    if(state_!=Playing||currentPlayer_!=aiColor_)return;
    Move m=getBestMove(aiColor_);
    if(board_[m.x][m.y]==None)placeStone(m.x,m.y,aiColor_);
}
