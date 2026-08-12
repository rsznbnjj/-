#include "RegisterWidget.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QTimer>
#include <QRegularExpression>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPropertyAnimation>
#include <QEasingCurve>

RegisterWidget::RegisterWidget(NetworkManager* network, QWidget* parent)
    : QWidget(parent), network_(network)
{
    setWindowFlags(Qt::Window | Qt::FramelessWindowHint | Qt::WindowMinimizeButtonHint);
    setAttribute(Qt::WA_TranslucentBackground);
    setFixedSize(420, 600);
    setupUi(); applyQSS();
    connect(network_, &NetworkManager::packetReceived, this, &RegisterWidget::onCaptchaResponse);
}

// ── Paint: gradient bg + card shadow ──

void RegisterWidget::paintEvent(QPaintEvent*) {
    QPainter p(this); p.setRenderHint(QPainter::Antialiasing);
    p.setBrush(QColor(255,255,255)); p.setPen(Qt::NoPen);
    p.drawRoundedRect(rect(), 12, 12);
}

// ── UI ──

void RegisterWidget::setupUi() {
    QWidget* c = new QWidget(this); c->setObjectName("mainContainer");
    c->setGeometry(0,0,420,600);

    auto* tb = new QHBoxLayout(); tb->setContentsMargins(0,14,22,0); tb->addStretch();
    minBtn_ = new QPushButton(c); minBtn_->setObjectName("BtnMin");
    connect(minBtn_,&QPushButton::clicked,this,&QWidget::showMinimized); tb->addWidget(minBtn_);
    closeBtn_ = new QPushButton(c); closeBtn_->setObjectName("BtnClose");
    connect(closeBtn_,&QPushButton::clicked,this,&QWidget::close); tb->addWidget(closeBtn_);

    auto* title = new QLabel(QStringLiteral("\u521b\u5efa\u8d26\u53f7"),c);
    title->setObjectName("TitleLabel"); title->setAlignment(Qt::AlignCenter);

    userEdit_ = new QLineEdit(c); userEdit_->setObjectName("InputField");
    userEdit_->setPlaceholderText(QStringLiteral("\u7528\u6237\u540d (4-16\u4f4d\uff0c\u5b57\u6bcd\u5f00\u5934)"));
    emailEdit_ = new QLineEdit(c); emailEdit_->setObjectName("InputField");
    emailEdit_->setPlaceholderText(QStringLiteral("\u90ae\u7bb1"));
    passEdit_ = new QLineEdit(c); passEdit_->setObjectName("InputField"); passEdit_->setEchoMode(QLineEdit::Password);
    passEdit_->setPlaceholderText(QStringLiteral("\u5bc6\u7801 (8-32\u4f4d\uff0c\u81f3\u5c111\u5b57\u6bcd+1\u6570\u5b57)"));
    confirmEdit_ = new QLineEdit(c); confirmEdit_->setObjectName("InputField"); confirmEdit_->setEchoMode(QLineEdit::Password);
    confirmEdit_->setPlaceholderText(QStringLiteral("\u786e\u8ba4\u5bc6\u7801"));
    captchaEdit_ = new QLineEdit(c); captchaEdit_->setObjectName("InputField");
    captchaEdit_->setPlaceholderText(QStringLiteral("\u9a8c\u8bc1\u7801"));
    captchaBtn_ = new QPushButton(QStringLiteral("\u83b7\u53d6\u9a8c\u8bc1\u7801"),c);
    captchaBtn_->setObjectName("CaptchaButton"); captchaBtn_->setFixedWidth(110); captchaBtn_->setCursor(Qt::PointingHandCursor);
    connect(captchaBtn_,&QPushButton::clicked,this,&RegisterWidget::onGetCode);

    auto* capRow = new QHBoxLayout(); capRow->setSpacing(10); capRow->addWidget(captchaEdit_); capRow->addWidget(captchaBtn_);

    statusLabel_ = new QLabel("",c); statusLabel_->setObjectName("StatusLabel"); statusLabel_->setAlignment(Qt::AlignCenter);

    submitBtn_ = new QPushButton(QStringLiteral("\u6ce8 \u518c"),c);
    submitBtn_->setObjectName("FormBtn"); submitBtn_->setCursor(Qt::PointingHandCursor);
    connect(submitBtn_,&QPushButton::pressed,this,[=](){jellyPress(submitBtn_);});
    connect(submitBtn_,&QPushButton::released,this,[=](){jellyRelease(submitBtn_);});
    connect(submitBtn_,&QPushButton::clicked,this,&RegisterWidget::onSubmit);

    QWidget* loginRow = new QWidget(c); auto* lr = new QHBoxLayout(loginRow); lr->setContentsMargins(0,0,0,0); lr->setSpacing(4);
    auto* ll = new QLabel(QStringLiteral("\u5df2\u6709\u8d26\u53f7\uff1f")); ll->setStyleSheet("color:#8E8E93;font-size:13px;");
    lr->addStretch(); lr->addWidget(ll);
    resetBtn_ = new QPushButton(QStringLiteral("\u767b\u5f55")); resetBtn_->setObjectName("SignUpLink"); resetBtn_->setCursor(Qt::PointingHandCursor);
    connect(resetBtn_,&QPushButton::clicked,this,&RegisterWidget::onReset); lr->addWidget(resetBtn_); lr->addStretch();

    auto* content = new QVBoxLayout(); content->setContentsMargins(36,4,36,24); content->setSpacing(10);
    content->addLayout(tb); content->addWidget(title); content->addSpacing(4);
    content->addWidget(userEdit_); content->addWidget(emailEdit_);
    content->addWidget(passEdit_); content->addWidget(confirmEdit_);
    content->addLayout(capRow); content->addWidget(statusLabel_);
    content->addSpacing(2); content->addWidget(submitBtn_);
    content->addSpacing(4); content->addWidget(loginRow);

    auto* cl = new QVBoxLayout(c); cl->setContentsMargins(0,0,0,0); cl->addLayout(content); cl->addStretch();
    auto* rl = new QVBoxLayout(this); rl->setContentsMargins(0,0,0,0); rl->addWidget(c);
}

// ── QSS ──

void RegisterWidget::applyQSS() {
    setStyleSheet(R"(
        * { font-family: "Segoe UI", "Microsoft YaHei", sans-serif; }
        QWidget#mainContainer { background-color: transparent; border-radius: 12px; }
        QPushButton#BtnClose,QPushButton#BtnMin { border-radius:11px;min-width:22px;max-width:22px;min-height:22px;max-height:22px;border:1px solid rgba(0,0,0,0.06); }
        QPushButton#BtnClose { background-color:#FF5F56; } QPushButton#BtnClose:hover { background-color:#FF3B30; }
        QPushButton#BtnMin { background-color:#007AFF; } QPushButton#BtnMin:hover { background-color:#0062CC; }
        QLabel#TitleLabel { font-size:28px;font-weight:700;color:#1D1D1F;padding:4px 0 6px 0; }
        QLabel#StatusLabel { font-size:12px;color:#8E8E93; }
        QLineEdit#InputField { background:#fff;border:1px solid #D1D1D6;border-radius:8px;padding:0 14px;font-size:14px;color:#1D1D1F;min-height:46px;max-height:46px; }
        QLineEdit#InputField:focus { border:2px solid #008080;padding:0 13px; }
        QLineEdit#InputField::placeholder { color:#AEAEB2; }
        QPushButton#FormBtn { background-color:#008080;color:#fff;border:none;border-radius:8px;font-size:16px;font-weight:600;min-height:48px;max-height:48px; }
        QPushButton#FormBtn:hover { background-color:#006666; } QPushButton#FormBtn:pressed { background-color:#004c4c; }
        QPushButton#FormBtn:disabled { background-color:#b3d4d4;color:rgba(255,255,255,0.7); }
        QPushButton#CaptchaButton { background:#fff;color:#008080;border:1px solid #008080;border-radius:8px;font-size:12px;font-weight:600;min-height:46px;max-height:46px; }
        QPushButton#CaptchaButton:hover { background:rgba(0,128,128,0.06); } QPushButton#CaptchaButton:disabled { border-color:#ccc;color:#ccc;background:#f5f5f5; }
        QPushButton#SignUpLink { background:transparent;border:none;color:#008080;font-size:13px;font-weight:600;padding:0; }
        QPushButton#SignUpLink:hover { text-decoration:underline; }
    )");
}

// ── Jelly + Drag ──

void RegisterWidget::jellyPress(QPushButton* b){if(!b||jellyTarget_)return;jellyTarget_=b;jellyBaseSize_=b->size();auto*a=new QPropertyAnimation(b,"geometry",this);QRect g=b->geometry();a->setDuration(80);a->setStartValue(g);a->setEndValue(QRect(g.x()+3,g.y()+3,g.width()-6,g.height()-6));a->setEasingCurve(QEasingCurve::InOutQuad);a->start(QAbstractAnimation::DeleteWhenStopped);}
void RegisterWidget::jellyRelease(QPushButton* b){if(!b||b!=jellyTarget_)return;jellyTarget_=nullptr;auto*a=new QPropertyAnimation(b,"geometry",this);QRect g=b->geometry();a->setDuration(320);a->setStartValue(g);a->setEndValue(QRect(g.x()-3,g.y()-3,jellyBaseSize_.width(),jellyBaseSize_.height()));a->setEasingCurve(QEasingCurve::OutBack);a->start(QAbstractAnimation::DeleteWhenStopped);}
void RegisterWidget::mousePressEvent(QMouseEvent*e){if(e->button()==Qt::LeftButton){dragPosition_=e->globalPos()-frameGeometry().topLeft();e->accept();}QWidget::mousePressEvent(e);}
void RegisterWidget::mouseMoveEvent(QMouseEvent*e){if(e->buttons()&Qt::LeftButton){move(e->globalPos()-dragPosition_);e->accept();}}

// ── Captcha ──

void RegisterWidget::onGetCode() {
    if(submitting_)return;
    QString e=emailEdit_->text().trimmed();
    if(e.isEmpty()){QMessageBox::warning(this,QStringLiteral("\u63d0\u793a"),QStringLiteral("\u8bf7\u5148\u8f93\u5165\u90ae\u7bb1"));return;}
    captchaCode_.clear();captchaBtn_->setEnabled(false);captchaBtn_->setText(QStringLiteral("\u53d1\u9001\u4e2d..."));
    QJsonObject r;r["email"]=e;QByteArray j=QJsonDocument(r).toJson(QJsonDocument::Compact);
    network_->sendPacket(1006,std::vector<uint8_t>(j.begin(),j.end()));
}
void RegisterWidget::onCaptchaResponse(quint16 cmdId,const QByteArray& body){
    if(cmdId!=1006)return;
    auto r=QJsonDocument::fromJson(body).object();
    if(r["code"].toInt()==0){
        captchaCode_=r["verifyCode"].toString();captchaBtn_->setText(QStringLiteral("\u5df2\u53d1\u9001"));captchaBtn_->setEnabled(false);
        captchaBtn_->setStyleSheet("#CaptchaButton{color:#008080;border:1px solid #008080;background:rgba(0,128,128,0.06);font-weight:bold;border-radius:8px;height:46px;font-size:13px;}");
        statusLabel_->setText(QStringLiteral("\u9a8c\u8bc1\u7801\u5df2\u53d1\u9001"));statusLabel_->setStyleSheet("font-size:12px;color:#34C759;");
        QWidget*mc=findChild<QWidget*>("mainContainer");
        auto*toast=new QLabel(QStringLiteral("\u9a8c\u8bc1\u7801: %1").arg(captchaCode_),this);
        toast->setAlignment(Qt::AlignCenter);toast->setStyleSheet("QLabel{background:#008080;color:white;font-size:22px;font-weight:bold;padding:10px 24px;border-radius:8px;}");
        toast->adjustSize();toast->move(mc?mc->width()/2-toast->width()/2+16:width()/2-toast->width()/2,20);toast->show();
        QTimer::singleShot(5000,toast,&QLabel::deleteLater);
    }else{captchaBtn_->setEnabled(true);captchaBtn_->setText(QStringLiteral("\u83b7\u53d6\u9a8c\u8bc1\u7801"));QMessageBox::warning(this,QStringLiteral("\u63d0\u793a"),r["message"].toString());}
}

// ── Submit ──

void RegisterWidget::onSubmit(){
    if(submitting_)return;
    QString u=userEdit_->text().trimmed(),e=emailEdit_->text().trimmed(),p=passEdit_->text(),c=confirmEdit_->text(),code=captchaEdit_->text().trimmed();
    if(u.length()<4){QMessageBox::warning(this,QStringLiteral("\u63d0\u793a"),QStringLiteral("\u7528\u6237\u540d\u81f3\u5c114\u4f4d"));return;}
    if(e.isEmpty()){QMessageBox::warning(this,QStringLiteral("\u63d0\u793a"),QStringLiteral("\u8bf7\u8f93\u5165\u90ae\u7bb1"));return;}
    if(p.length()<8){QMessageBox::warning(this,QStringLiteral("\u63d0\u793a"),QStringLiteral("\u5bc6\u7801\u81f3\u5c118\u4f4d"));return;}
    QRegularExpression lr("[a-zA-Z]"),dr("[0-9]");
    if(!lr.match(p).hasMatch()||!dr.match(p).hasMatch()){QMessageBox::warning(this,QStringLiteral("\u63d0\u793a"),QStringLiteral("\u5bc6\u7801\u9700\u81f3\u5c111\u5b57\u6bcd+1\u6570\u5b57"));return;}
    if(p!=c){QMessageBox::warning(this,QStringLiteral("\u63d0\u793a"),QStringLiteral("\u4e24\u6b21\u5bc6\u7801\u4e0d\u4e00\u81f4"));return;}
    if(captchaCode_.isEmpty()){QMessageBox::warning(this,QStringLiteral("\u63d0\u793a"),QStringLiteral("\u8bf7\u5148\u83b7\u53d6\u9a8c\u8bc1\u7801"));return;}
    if(code!=captchaCode_){QMessageBox::warning(this,QStringLiteral("\u63d0\u793a"),QStringLiteral("\u9a8c\u8bc1\u7801\u9519\u8bef"));return;}
    submitting_=true;submitBtn_->setEnabled(false);submitBtn_->setText(QStringLiteral("\u6ce8\u518c\u4e2d..."));
    statusLabel_->setText(QStringLiteral("\u63d0\u4ea4\u4e2d..."));statusLabel_->setStyleSheet("font-size:12px;color:#FF9F0A;");
    auto*conn=new QMetaObject::Connection();
    *conn=connect(network_,&NetworkManager::packetReceived,this,[this,conn,u](quint16 cid,const QByteArray&body){
        if(cid!=1001)return;disconnect(*conn);delete conn;
        auto r=QJsonDocument::fromJson(body).object();submitting_=false;submitBtn_->setEnabled(true);submitBtn_->setText(QStringLiteral("\u6ce8 \u518c"));
        if(r["code"].toInt()==0){QMessageBox::information(this,QStringLiteral("\u6210\u529f"),QStringLiteral("\u6ce8\u518c\u6210\u529f\uff01"));emit registerSuccess(u);close();}
        else{QMessageBox::warning(this,QStringLiteral("\u5931\u8d25"),r["message"].toString());}
    });
    QJsonObject req;req["username"]=u;req["email"]=e;req["password"]=p;req["code"]=code;
    QByteArray j=QJsonDocument(req).toJson(QJsonDocument::Compact);
    network_->sendPacket(1001,std::vector<uint8_t>(j.begin(),j.end()));
}
void RegisterWidget::onReset(){close();}
