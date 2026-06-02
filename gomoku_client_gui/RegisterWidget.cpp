#include "RegisterWidget.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QTimer>
#include <QRegularExpression>

RegisterWidget::RegisterWidget(NetworkManager* network, QWidget* parent)
    : QWidget(parent), network_(network)
{
    setupUi();
    setWindowTitle("注册新账号");
    setFixedSize(400, 460);
    setStyleSheet("RegisterWidget{background:#F7F9FA;}");

    // Listen for captcha responses
    connect(network_, &NetworkManager::packetReceived,
            this, &RegisterWidget::onCaptchaResponse);
}

void RegisterWidget::setupUi() {
    auto* main = new QVBoxLayout(this);
    main->setContentsMargins(40, 30, 40, 30);
    main->setSpacing(12);

    auto* title = new QLabel("注册新账号");
    title->setAlignment(Qt::AlignCenter);
    title->setStyleSheet("font-size: 22px; font-weight: bold; color: #333; padding: 6px 0;");
    main->addWidget(title);
    main->addSpacing(6);

    auto* form = new QFormLayout();
    form->setSpacing(10);

    userEdit_ = new QLineEdit();
    userEdit_->setPlaceholderText("4-16位，字母开头，可含数字下划线");
    userEdit_->setMinimumHeight(40);
    form->addRow("用户名:", userEdit_);

    emailEdit_ = new QLineEdit();
    emailEdit_->setPlaceholderText("用于找回密码，如 user@example.com");
    emailEdit_->setMinimumHeight(40);
    form->addRow("邮箱:", emailEdit_);

    passEdit_ = new QLineEdit();
    passEdit_->setEchoMode(QLineEdit::Password);
    passEdit_->setPlaceholderText("8-32位，至少1个字母+1个数字");
    passEdit_->setMinimumHeight(40);
    form->addRow("密码:", passEdit_);

    confirmEdit_ = new QLineEdit();
    confirmEdit_->setEchoMode(QLineEdit::Password);
    confirmEdit_->setPlaceholderText("请再次输入密码");
    confirmEdit_->setMinimumHeight(40);
    form->addRow("确认密码:", confirmEdit_);

    main->addLayout(form);

    // Captcha
    auto* capRow = new QHBoxLayout();
    captchaEdit_ = new QLineEdit();
    captchaEdit_->setPlaceholderText("验证码");
    captchaEdit_->setMinimumHeight(40);
    capRow->addWidget(captchaEdit_);
    captchaBtn_ = new QPushButton("获取验证码");
    captchaBtn_->setFixedWidth(100);
    captchaBtn_->setMinimumHeight(40);
    connect(captchaBtn_, &QPushButton::clicked, this, &RegisterWidget::onGetCode);
    capRow->addWidget(captchaBtn_);
    main->addLayout(capRow);

    // Status
    statusLabel_ = new QLabel("");
    statusLabel_->setAlignment(Qt::AlignCenter);
    main->addWidget(statusLabel_);

    // Buttons
    submitBtn_ = new QPushButton("提交注册");
    submitBtn_->setMinimumHeight(42);
    submitBtn_->setStyleSheet("QPushButton{background:#1890FF;color:#FFF;border-radius:6px;font-size:15px;font-weight:bold;}"
                              "QPushButton:hover{background:#40A9FF;}"
                              "QPushButton:disabled{background:#B0D4FF;}");
    main->addWidget(submitBtn_);

    resetBtn_ = new QPushButton("重置");
    resetBtn_->setMinimumHeight(36);
    resetBtn_->setStyleSheet("QPushButton{background:#FFF;color:#333;border:1px solid #D9D9D9;border-radius:6px;font-size:13px;}");
    main->addWidget(resetBtn_);

    connect(submitBtn_, &QPushButton::clicked, this, &RegisterWidget::onSubmit);
    connect(resetBtn_, &QPushButton::clicked, this, &RegisterWidget::onReset);

    // QSS for inputs
    setStyleSheet(styleSheet() + R"(
        QLineEdit{background:#F2F3F5;border:1px solid transparent;border-radius:6px;padding-left:10px;font-size:14px;color:#333;}
        QLineEdit:focus{background:#FFF;border:1px solid #1890FF;}
        QPushButton#captchaBtn{background:#FFF;color:#1890FF;border:1px solid #1890FF;border-radius:6px;font-size:12px;}
        QPushButton#captchaBtn:hover{background:#E6F7FF;}
        QPushButton#captchaBtn:disabled{color:#CCC;border-color:#E8E8E8;}
    )");
    captchaBtn_->setObjectName("captchaBtn");
}

void RegisterWidget::onGetCode() {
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

void RegisterWidget::onCaptchaResponse(quint16 cmdId, const QByteArray& body) {
    if (cmdId != 1006) return;
    auto r = QJsonDocument::fromJson(body).object();
    if (r["code"].toInt() == 0) {
        captchaCode_ = r["verifyCode"].toString();
        captchaBtn_->setText("验证码: " + captchaCode_);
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
        captchaBtn_->setEnabled(true);
        captchaBtn_->setText("获取验证码");
        QMessageBox::warning(this, "提示", r["message"].toString());
    }
}

void RegisterWidget::onSubmit() {
    if (submitting_) return;
    QString user = userEdit_->text().trimmed();
    QString pass = passEdit_->text();
    QString confirm = confirmEdit_->text();
    QString code = captchaEdit_->text().trimmed();

    // Validation (YunPan-style combined checks)
    if (user.length() < 4 || user.length() > 16) {
        QMessageBox::warning(this, "输入提示", "用户名需要4-16位"); return;
    }
    QRegularExpression userRe("^[a-zA-Z][a-zA-Z0-9_]*$");
    if (!userRe.match(user).hasMatch()) {
        QMessageBox::warning(this, "输入提示", "用户名必须以字母开头，只允许字母、数字、下划线"); return;
    }
    if (pass.length() < 8 || pass.length() > 32) {
        QMessageBox::warning(this, "输入提示", "密码需要8-32位"); return;
    }
    QRegularExpression lr("[a-zA-Z]"), dr("[0-9]");
    if (!lr.match(pass).hasMatch() || !dr.match(pass).hasMatch()) {
        QMessageBox::warning(this, "输入提示", "密码必须包含至少1个字母和1个数字"); return;
    }
    if (pass != confirm) {
        QMessageBox::warning(this, "提示", "两次输入的密码不一致"); return;
    }
    if (captchaCode_.isEmpty()) {
        QMessageBox::warning(this, "提示", "请先获取验证码"); return;
    }
    if (code != captchaCode_) {
        QMessageBox::warning(this, "提示", "验证码错误，请重新获取"); return;
    }

    QString email = emailEdit_->text().trimmed();
    if (email.isEmpty()) {
        QMessageBox::warning(this, "提示", "请输入邮箱"); return;
    }

    submitting_ = true;
    submitBtn_->setEnabled(false);
    submitBtn_->setText("提交中...");
    statusLabel_->setText("正在注册...");
    statusLabel_->setStyleSheet("font-size:12px;color:orange;");

    // Send register request (NetworkManager is async, no thread needed)
    QJsonObject req;
    req["username"] = user; req["password"] = pass;
    req["email"] = email; req["code"] = code;
    QByteArray j = QJsonDocument(req).toJson(QJsonDocument::Compact);
    network_->sendPacket(1001, std::vector<uint8_t>(j.begin(), j.end()));

    // Handle response (connected in parent)
    auto* conn = new QMetaObject::Connection();
    *conn = connect(network_, &NetworkManager::packetReceived, this,
        [this, conn](quint16 cmdId, const QByteArray& body) {
        if (cmdId != 1001) return;
        disconnect(*conn); delete conn;
        auto r = QJsonDocument::fromJson(body).object();
        int code = r["code"].toInt(-1);
        submitting_ = false;
        submitBtn_->setEnabled(true);
        submitBtn_->setText("提交注册");
        statusLabel_->setText("");

        if (code == 0) {
            QMessageBox::information(this, "恭喜", "注册成功！\n请返回登录界面登录。");
            emit registerSuccess(r["username"].toString());
            close();
        } else {
            QMessageBox::warning(this, "注册失败", r["message"].toString());
        }
    });
}

void RegisterWidget::onReset() {
    userEdit_->clear(); emailEdit_->clear(); passEdit_->clear(); confirmEdit_->clear(); captchaEdit_->clear();
    captchaCode_.clear();
    captchaBtn_->setEnabled(true); captchaBtn_->setText("获取验证码");
    captchaBtn_->setStyleSheet("");
    statusLabel_->clear();
}
