#include "CreateRoomDialog.h"
#include "network/NetworkManager.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>

CreateRoomDialog::CreateRoomDialog(NetworkManager* network, const QString& sessionId,
                                     QWidget* parent)
    : QDialog(parent), network_(network), sessionId_(sessionId)
{
    setWindowFlags(Qt::Window | Qt::FramelessWindowHint | Qt::Dialog);
    setAttribute(Qt::WA_TranslucentBackground);
    setFixedSize(380, 400);
    setupUi(); applyQSS();

    responseConn_ = connect(network_, &NetworkManager::packetReceived,
                             this, &CreateRoomDialog::onResponse);
}

void CreateRoomDialog::paintEvent(QPaintEvent*) {
    QPainter p(this); p.setRenderHint(QPainter::Antialiasing);
    p.setBrush(QColor(255,255,255)); p.setPen(Qt::NoPen);
    p.drawRoundedRect(rect(), 12, 12);
}
void CreateRoomDialog::mousePressEvent(QMouseEvent* e) {
    if(e->button()==Qt::LeftButton){dragPosition_=e->globalPos()-frameGeometry().topLeft();e->accept();}
    QDialog::mousePressEvent(e);
}
void CreateRoomDialog::mouseMoveEvent(QMouseEvent* e) {
    if(e->buttons()&Qt::LeftButton){move(e->globalPos()-dragPosition_);e->accept();}
}

void CreateRoomDialog::setupUi() {
    auto* c = new QWidget(this); c->setObjectName("mainContainer");
    auto* rl = new QVBoxLayout(this); rl->setContentsMargins(0,0,0,0); rl->addWidget(c);

    auto* layout = new QVBoxLayout(c);
    layout->setContentsMargins(36, 4, 36, 24); layout->setSpacing(10);

    auto* tb = new QHBoxLayout(); tb->addStretch();
    closeBtn_ = new QPushButton(c); closeBtn_->setObjectName("BtnClose");
    connect(closeBtn_,&QPushButton::clicked,this,&QDialog::reject);
    tb->addWidget(closeBtn_); layout->addLayout(tb);

    auto* title = new QLabel(QStringLiteral("\u521b\u5efa\u623f\u95f4"),c);
    title->setObjectName("TitleLabel"); title->setAlignment(Qt::AlignCenter);
    layout->addWidget(title);
    layout->addSpacing(4);

    nameEdit_ = new QLineEdit(c); nameEdit_->setObjectName("InputField");
    nameEdit_->setPlaceholderText(QStringLiteral("\u623f\u95f4\u540d\u79f0"));
    layout->addWidget(nameEdit_);

    passEdit_ = new QLineEdit(c); passEdit_->setObjectName("InputField");
    passEdit_->setPlaceholderText(QStringLiteral("\u623f\u95f4\u5bc6\u7801 (\u53ef\u9009)"));
    layout->addWidget(passEdit_);

    playersCombo_ = new QComboBox(c); playersCombo_->addItems({"2", "3", "4"});
    playersCombo_->setCurrentIndex(0); playersCombo_->setStyleSheet("QComboBox{min-height:40px;border:1px solid #D1D1D6;border-radius:8px;padding:0 14px;font-size:14px;}");
    layout->addWidget(playersCombo_);

    boardCombo_ = new QComboBox(c); boardCombo_->addItems({"15x15", "19x19"});
    boardCombo_->setCurrentIndex(0); boardCombo_->setStyleSheet("QComboBox{min-height:40px;border:1px solid #D1D1D6;border-radius:8px;padding:0 14px;font-size:14px;}");
    layout->addWidget(boardCombo_);

    statusLabel_ = new QLabel("",c); statusLabel_->setObjectName("StatusLabel"); statusLabel_->setAlignment(Qt::AlignCenter);
    layout->addWidget(statusLabel_);

    submitBtn_ = new QPushButton(QStringLiteral("\u521b\u5efa"),c);
    submitBtn_->setObjectName("FormBtn"); submitBtn_->setCursor(Qt::PointingHandCursor);
    connect(submitBtn_,&QPushButton::clicked,this,&CreateRoomDialog::onSubmit);
    layout->addWidget(submitBtn_);
}

void CreateRoomDialog::applyQSS() {
    setStyleSheet(R"(
        * { font-family: "Segoe UI", "Microsoft YaHei", sans-serif; }
        QWidget#mainContainer { background-color: transparent; }
        QPushButton#BtnClose { border-radius:11px;min-width:22px;max-width:22px;min-height:22px;max-height:22px;border:1px solid rgba(0,0,0,0.06);background-color:#FF5F56; }
        QPushButton#BtnClose:hover { background-color:#FF3B30; }
        QLabel#TitleLabel { font-size:24px;font-weight:700;color:#1D1D1F;padding:4px 0 6px 0; }
        QLabel#StatusLabel { font-size:12px;color:#8E8E93; }
        QLineEdit#InputField { background:#fff;border:1px solid #D1D1D6;border-radius:8px;padding:0 14px;font-size:14px;color:#1D1D1F;min-height:42px;max-height:42px; }
        QLineEdit#InputField:focus { border:2px solid #008080; }
        QLineEdit#InputField::placeholder { color:#AEAEB2; }
        QPushButton#FormBtn { background-color:#008080;color:#fff;border:none;border-radius:8px;font-size:16px;font-weight:600;min-height:46px;max-height:46px; }
        QPushButton#FormBtn:hover { background-color:#006666; }
        QPushButton#FormBtn:disabled { background-color:#b3d4d4;color:rgba(255,255,255,0.7); }
    )");
}

void CreateRoomDialog::onSubmit() {
    if(submitting_) return;
    QString name = nameEdit_->text().trimmed();
    if(name.isEmpty()) name = QStringLiteral("\u65b0\u623f\u95f4");
    submitting_ = true; submitBtn_->setEnabled(false); submitBtn_->setText(QStringLiteral("\u521b\u5efa\u4e2d..."));
    QJsonObject req;
    req["sessionId"] = sessionId_;
    req["name"] = name;
    req["password"] = passEdit_->text().trimmed();
    req["maxPlayers"] = playersCombo_->currentText().toInt();
    req["boardSize"] = boardCombo_->currentText().left(2).toInt();
    req["timeLimit"] = 900;
    QByteArray j = QJsonDocument(req).toJson(QJsonDocument::Compact);
    network_->sendPacket(3001, std::vector<uint8_t>(j.begin(), j.end()));
}

void CreateRoomDialog::onResponse(quint16 cmdId, const QByteArray& body) {
    if(cmdId != 3001) return;
    disconnect(responseConn_);
    auto r = QJsonDocument::fromJson(body).object();
    submitting_ = false;
    if(r["code"].toInt() == 0) {
        createdRoomId_ = r["roomId"].toInt();
        QMessageBox::information(this, QStringLiteral("\u6210\u529f"), QStringLiteral("\u623f\u95f4\u521b\u5efa\u6210\u529f\uff01"));
        accept();
    } else {
        submitBtn_->setEnabled(true); submitBtn_->setText(QStringLiteral("\u521b\u5efa"));
        QMessageBox::warning(this, QStringLiteral("\u5931\u8d25"), r["message"].toString());
    }
}
