#include "ChangePasswordDialog.h"
#include "network/NetworkManager.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QTimer>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPropertyAnimation>
#include <QEasingCurve>

ChangePasswordDialog::ChangePasswordDialog(NetworkManager* network,
                                             const QString& sessionId,
                                             QWidget* parent)
    : QDialog(parent), network_(network), sessionId_(sessionId)
{
    setWindowFlags(Qt::Window | Qt::FramelessWindowHint | Qt::Dialog);
    setAttribute(Qt::WA_TranslucentBackground);
    setFixedSize(420, 460);
    setupUi(); applyQSS();

    connect(network_, &NetworkManager::packetReceived, this, [this](quint16 cid, const QByteArray& b){
        if(cid!=1004)return;auto r=QJsonDocument::fromJson(b).object();
        if(r["code"].toInt()==0){
            statusLabel_->setText("\u5bc6\u7801\u4fee\u6539\u6210\u529f\uff01");
            statusLabel_->setStyleSheet("color:#34C759;font-size:14px;font-weight:bold;");
            QTimer::singleShot(800,this,[this](){QMessageBox::information(this,"\u6210\u529f","\u5bc6\u7801\u4fee\u6539\u6210\u529f\uff01");accept();});
        }else{statusLabel_->setText(r["message"].toString());statusLabel_->setStyleSheet("color:#FF3B30;font-size:13px;");submitBtn_->setEnabled(true);}
    });
}

void ChangePasswordDialog::paintEvent(QPaintEvent*) {
    QPainter p(this); p.setRenderHint(QPainter::Antialiasing);
    p.setBrush(QColor(255,255,255)); p.setPen(Qt::NoPen);
    p.drawRoundedRect(rect(), 12, 12);
}

void ChangePasswordDialog::setupUi() {
    QWidget* c=new QWidget(this);c->setObjectName("mainContainer");c->setGeometry(0,0,420,460);

    auto* tb=new QHBoxLayout();tb->setContentsMargins(0,14,22,0);tb->addStretch();
    closeBtn_=new QPushButton(c);closeBtn_->setObjectName("BtnClose");
    connect(closeBtn_,&QPushButton::clicked,this,&QDialog::reject);tb->addWidget(closeBtn_);

    auto* title=new QLabel("\u4fee\u6539\u5bc6\u7801",c);
    title->setObjectName("TitleLabel");title->setAlignment(Qt::AlignCenter);

    oldPassEdit_=new QLineEdit(c);oldPassEdit_->setObjectName("InputField");oldPassEdit_->setEchoMode(QLineEdit::Password);
    oldPassEdit_->setPlaceholderText("\u5f53\u524d\u5bc6\u7801");
    newPassEdit_=new QLineEdit(c);newPassEdit_->setObjectName("InputField");newPassEdit_->setEchoMode(QLineEdit::Password);
    newPassEdit_->setPlaceholderText("\u65b0\u5bc6\u7801 (8-32\u4f4d)");
    confirmEdit_=new QLineEdit(c);confirmEdit_->setObjectName("InputField");confirmEdit_->setEchoMode(QLineEdit::Password);
    confirmEdit_->setPlaceholderText("\u786e\u8ba4\u65b0\u5bc6\u7801");

    statusLabel_=new QLabel("",c);statusLabel_->setObjectName("StatusLabel");statusLabel_->setAlignment(Qt::AlignCenter);

    submitBtn_=new QPushButton("\u786e\u8ba4\u4fee\u6539",c);
    submitBtn_->setObjectName("FormBtn");submitBtn_->setCursor(Qt::PointingHandCursor);
    connect(submitBtn_,&QPushButton::pressed,this,[=](){jellyPress(submitBtn_);});
    connect(submitBtn_,&QPushButton::released,this,[=](){jellyRelease(submitBtn_);});
    connect(submitBtn_,&QPushButton::clicked,this,&ChangePasswordDialog::onSubmit);

    auto* content=new QVBoxLayout();content->setContentsMargins(36,4,36,24);content->setSpacing(10);
    content->addLayout(tb);content->addWidget(title);content->addSpacing(4);
    content->addWidget(oldPassEdit_);content->addWidget(newPassEdit_);content->addWidget(confirmEdit_);
    content->addWidget(statusLabel_);content->addSpacing(2);content->addWidget(submitBtn_);

    auto* cl=new QVBoxLayout(c);cl->setContentsMargins(0,0,0,0);cl->addLayout(content);cl->addStretch();
    auto* rl=new QVBoxLayout(this);rl->setContentsMargins(0,0,0,0);rl->addWidget(c);
}

void ChangePasswordDialog::applyQSS() {
    setStyleSheet(R"(
        * { font-family: "Segoe UI", "Microsoft YaHei", sans-serif; }
        QWidget#mainContainer { background-color: transparent; border-radius: 12px; }
        QPushButton#BtnClose { border-radius:11px;min-width:22px;max-width:22px;min-height:22px;max-height:22px;border:1px solid rgba(0,0,0,0.06);background-color:#FF5F56; }
        QPushButton#BtnClose:hover { background-color:#FF3B30; }
        QLabel#TitleLabel { font-size:28px;font-weight:700;color:#1D1D1F;padding:4px 0 6px 0; }
        QLabel#StatusLabel { font-size:12px;color:#8E8E93; }
        QLineEdit#InputField { background:#fff;border:1px solid #D1D1D6;border-radius:8px;padding:0 14px;font-size:14px;color:#1D1D1F;min-height:46px;max-height:46px; }
        QLineEdit#InputField:focus { border:2px solid #008080;padding:0 13px; }
        QLineEdit#InputField::placeholder { color:#AEAEB2; }
        QPushButton#FormBtn { background-color:#008080;color:#fff;border:none;border-radius:8px;font-size:16px;font-weight:600;min-height:48px;max-height:48px; }
        QPushButton#FormBtn:hover { background-color:#006666; } QPushButton#FormBtn:pressed { background-color:#004c4c; }
        QPushButton#FormBtn:disabled { background-color:#b3d4d4;color:rgba(255,255,255,0.7); }
    )");
}

void ChangePasswordDialog::jellyPress(QPushButton* b){if(!b||jellyTarget_)return;jellyTarget_=b;jellyBaseSize_=b->size();auto*a=new QPropertyAnimation(b,"geometry",this);QRect g=b->geometry();a->setDuration(80);a->setStartValue(g);a->setEndValue(QRect(g.x()+3,g.y()+3,g.width()-6,g.height()-6));a->setEasingCurve(QEasingCurve::InOutQuad);a->start(QAbstractAnimation::DeleteWhenStopped);}
void ChangePasswordDialog::jellyRelease(QPushButton* b){if(!b||b!=jellyTarget_)return;jellyTarget_=nullptr;auto*a=new QPropertyAnimation(b,"geometry",this);QRect g=b->geometry();a->setDuration(320);a->setStartValue(g);a->setEndValue(QRect(g.x()-3,g.y()-3,jellyBaseSize_.width(),jellyBaseSize_.height()));a->setEasingCurve(QEasingCurve::OutBack);a->start(QAbstractAnimation::DeleteWhenStopped);}
void ChangePasswordDialog::mousePressEvent(QMouseEvent*e){if(e->button()==Qt::LeftButton){dragPosition_=e->globalPos()-frameGeometry().topLeft();e->accept();}QDialog::mousePressEvent(e);}
void ChangePasswordDialog::mouseMoveEvent(QMouseEvent*e){if(e->buttons()&Qt::LeftButton){move(e->globalPos()-dragPosition_);e->accept();}}

void ChangePasswordDialog::onSubmit(){
    QString op=oldPassEdit_->text(),np=newPassEdit_->text(),cf=confirmEdit_->text();
    if(op.isEmpty()){statusLabel_->setText("\u8bf7\u8f93\u5165\u5f53\u524d\u5bc6\u7801");statusLabel_->setStyleSheet("color:#FF3B30;font-size:13px;");return;}
    if(np.length()<8||np.length()>32){statusLabel_->setText("\u65b0\u5bc6\u7801\u9700\u89818-32\u4f4d");statusLabel_->setStyleSheet("color:#FF3B30;font-size:13px;");return;}
    QRegularExpression lr("[a-zA-Z]"),dr("[0-9]");
    if(!lr.match(np).hasMatch()||!dr.match(np).hasMatch()){statusLabel_->setText("\u81f3\u5c111\u5b57\u6bcd+1\u6570\u5b57");statusLabel_->setStyleSheet("color:#FF3B30;font-size:13px;");return;}
    if(np!=cf){statusLabel_->setText("\u4e24\u6b21\u5bc6\u7801\u4e0d\u4e00\u81f4");statusLabel_->setStyleSheet("color:#FF3B30;font-size:13px;");return;}
    submitBtn_->setEnabled(false);submitBtn_->setText("\u4fee\u6539\u4e2d...");
    statusLabel_->setText("\u6b63\u5728\u4fee\u6539...");statusLabel_->setStyleSheet("color:#FF9F0A;font-size:13px;");
    QJsonObject r;r["sessionId"]=sessionId_;r["oldPassword"]=op;r["newPassword"]=np;
    QByteArray j=QJsonDocument(r).toJson(QJsonDocument::Compact);
    network_->sendPacket(1004,std::vector<uint8_t>(j.begin(),j.end()));
}
