#include "ForgotPwdWidget.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QRegularExpression>
#include <QTimer>
#include <QLabel>

ForgotPwdWidget::ForgotPwdWidget(NetworkManager* network, QWidget* parent)
    : QWidget(parent), network_(network)
{
    setupUi();
    setWindowTitle("找回密码");
    setFixedSize(400, 380);
    setStyleSheet("ForgotPwdWidget{background:#F7F9FA;}");

    connect(network_, &NetworkManager::packetReceived,
            this, &ForgotPwdWidget::onCaptchaResponse);
}

void ForgotPwdWidget::setupUi() {
    auto* main = new QVBoxLayout(this);
    main->setContentsMargins(40, 30, 40, 30);
    main->setSpacing(12);

    auto* title = new QLabel("找回密码");
    title->setAlignment(Qt::AlignCenter);
    title->setStyleSheet("font-size: 22px;font-weight:bold;color:#333;padding:6px 0;");
    main->addWidget(title);
    main->addSpacing(6);

    auto* form = new QFormLayout();
    form->setSpacing(10);

    emailEdit_ = new QLineEdit();
    emailEdit_->setPlaceholderText("请输入注册时使用的邮箱");
    emailEdit_->setMinimumHeight(40);
    form->addRow("邮箱:", emailEdit_);

    newPassEdit_ = new QLineEdit();
    newPassEdit_->setEchoMode(QLineEdit::Password);
    newPassEdit_->setPlaceholderText("8-32位，至少1个字母+1个数字");
    newPassEdit_->setMinimumHeight(40);
    form->addRow("新密码:", newPassEdit_);

    confirmEdit_ = new QLineEdit();
    confirmEdit_->setEchoMode(QLineEdit::Password);
    confirmEdit_->setPlaceholderText("请再次输入新密码");
    confirmEdit_->setMinimumHeight(40);
    form->addRow("确认新密码:", confirmEdit_);

    main->addLayout(form);

    auto* capRow = new QHBoxLayout();
    captchaEdit_ = new QLineEdit();
    captchaEdit_->setPlaceholderText("验证码");
    captchaEdit_->setMinimumHeight(40);
    capRow->addWidget(captchaEdit_);
    captchaBtn_ = new QPushButton("获取验证码");
    captchaBtn_->setFixedWidth(100);
    captchaBtn_->setMinimumHeight(40);
    connect(captchaBtn_, &QPushButton::clicked, this, &ForgotPwdWidget::onGetCode);
    capRow->addWidget(captchaBtn_);
    main->addLayout(capRow);

    statusLabel_ = new QLabel("");
    statusLabel_->setAlignment(Qt::AlignCenter);
    main->addWidget(statusLabel_);

    submitBtn_ = new QPushButton("重置密码");
    submitBtn_->setMinimumHeight(42);
    submitBtn_->setStyleSheet("QPushButton{background:#1890FF;color:#FFF;border-radius:6px;font-size:15px;font-weight:bold;}"
                              "QPushButton:hover{background:#40A9FF;}QPushButton:disabled{background:#B0D4FF;}");
    main->addWidget(submitBtn_);
    connect(submitBtn_, &QPushButton::clicked, this, &ForgotPwdWidget::onSubmit);

    setStyleSheet(styleSheet() + R"(
        QLineEdit{background:#F2F3F5;border:1px solid transparent;border-radius:6px;padding-left:10px;font-size:14px;color:#333;}
        QLineEdit:focus{background:#FFF;border:1px solid #1890FF;}
    )");
}

void ForgotPwdWidget::onGetCode() {
    if (submitting_) return;
    QString e = emailEdit_->text().trimmed();
    if (e.isEmpty()) { QMessageBox::warning(this, "提示", "请先输入邮箱"); return; }
    if (!e.contains('@') || !e.contains('.')) { QMessageBox::warning(this, "提示", "邮箱格式不正确"); return; }
    captchaCode_.clear();
    captchaBtn_->setEnabled(false);
    captchaBtn_->setText("发送中...");
    QJsonObject r; r["email"] = e;
    QByteArray j = QJsonDocument(r).toJson(QJsonDocument::Compact);
    network_->sendPacket(1006, std::vector<uint8_t>(j.begin(), j.end()));
}

void ForgotPwdWidget::onCaptchaResponse(quint16 cmdId, const QByteArray& body) {
    if (cmdId != 1006) return;
    auto r = QJsonDocument::fromJson(body).object();
    if (r["code"].toInt() == 0) {
        captchaCode_ = r["verifyCode"].toString();
        captchaBtn_->setText("已发送");
        captchaBtn_->setEnabled(false);
        captchaBtn_->setStyleSheet("QPushButton{color:green;border-color:green;background:#F6FFED;font-weight:bold;}");
        statusLabel_->setText("验证码已发送，5分钟内有效");
        statusLabel_->setStyleSheet("font-size:12px;color:green;");
        // Toast popup at top, auto-hide after 5s
        auto* toast = new QLabel(QString("验证码: %1").arg(captchaCode_), this);
        toast->setAlignment(Qt::AlignCenter);
        toast->setStyleSheet(
            "QLabel{background:#1890FF;color:white;font-size:28px;font-weight:bold;"
            "padding:16px 32px;border-radius:10px;}");
        toast->adjustSize();
        toast->move((width() - toast->width()) / 2, 15);
        toast->show();
        QTimer::singleShot(5000, toast, &QLabel::deleteLater);
    } else {
        captchaBtn_->setEnabled(true); captchaBtn_->setText("获取验证码");
        QMessageBox::warning(this, "提示", r["message"].toString());
    }
}

void ForgotPwdWidget::onSubmit() {
    if (submitting_) return;
    QString email = emailEdit_->text().trimmed();
    QString pass = newPassEdit_->text();
    QString confirm = confirmEdit_->text();
    QString code = captchaEdit_->text().trimmed();

    if (email.isEmpty()) { QMessageBox::warning(this, "提示", "请输入邮箱"); return; }
    if (pass.length() < 8) { QMessageBox::warning(this, "提示", "新密码需要8-32位"); return; }
    QRegularExpression lr("[a-zA-Z]"), dr("[0-9]");
    if (!lr.match(pass).hasMatch() || !dr.match(pass).hasMatch()) {
        QMessageBox::warning(this, "提示", "密码必须包含至少1个字母和1个数字"); return;
    }
    if (pass != confirm) { QMessageBox::warning(this, "提示", "两次密码不一致"); return; }
    if (captchaCode_.isEmpty()) { QMessageBox::warning(this, "提示", "请先获取验证码"); return; }
    if (code != captchaCode_) { QMessageBox::warning(this, "提示", "验证码错误"); return; }

    submitting_ = true;
    submitBtn_->setEnabled(false); submitBtn_->setText("重置中...");
    statusLabel_->setText("正在重置...");
    statusLabel_->setStyleSheet("font-size:12px;color:orange;");

    auto* conn = new QMetaObject::Connection();
    *conn = connect(network_, &NetworkManager::packetReceived, this,
        [this, conn, email, pass, code](quint16 cmdId, const QByteArray& body) {
        if (cmdId != 1005) return;
        disconnect(*conn); delete conn;
        auto r = QJsonDocument::fromJson(body).object();
        submitting_ = false; submitBtn_->setEnabled(true); submitBtn_->setText("重置密码");
        if (r["code"].toInt() == 0) {
            QMessageBox::information(this, "成功", "密码重置成功！请使用新密码登录。");
            close();
        } else {
            QMessageBox::warning(this, "重置失败", r["message"].toString());
        }
    });

    QJsonObject req;
    req["email"] = email;
    req["code"] = code; req["newPassword"] = pass;
    QByteArray j = QJsonDocument(req).toJson(QJsonDocument::Compact);
    network_->sendPacket(1005, std::vector<uint8_t>(j.begin(), j.end()));
}
