#include "LoginWidget.h"
#include "RegisterWidget.h"
#include "ForgotPwdWidget.h"
#include "network/NetworkManager.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QTimer>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPropertyAnimation>
#include <QEasingCurve>

LoginWidget* LoginWidget::s_instance = nullptr;
QString LoginWidget::s_username;

LoginWidget::LoginWidget(QWidget* parent) : QWidget(parent) {
    s_instance = this;
    network_ = new NetworkManager(this);

    setWindowFlags(Qt::Window | Qt::FramelessWindowHint | Qt::WindowMinimizeButtonHint);
    setAttribute(Qt::WA_TranslucentBackground);
    setFixedSize(420, 540);

    connect(network_, &NetworkManager::connected, this, &LoginWidget::onConnected);
    connect(network_, &NetworkManager::handshakeDone, this, &LoginWidget::onHandshakeDone);
    connect(network_, &NetworkManager::disconnected, this, &LoginWidget::onDisconnected);
    connect(network_, &NetworkManager::errorOccurred, this, &LoginWidget::onNetworkError);

    setupUi();
    applyQSS();

    network_->setServerFingerprint("SHA256:990e07a7b30b6bcc68cd654da130b5c6a7ae9e8ec4f5d2c76e3ea392633cdd38");
    network_->connectToServer("192.168.84.129", 9527);
}

LoginWidget::~LoginWidget() { network_->disconnect(); }

// ============================================================================
// Paint — gradient bg + white card shadow
// ============================================================================

void LoginWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setBrush(QColor(255,255,255));
    p.setPen(Qt::NoPen);
    p.drawRoundedRect(rect(), 12, 12);
}

// ============================================================================
// UI 鈥?akshat-patel28 "Welcome back" layout
// ============================================================================

void LoginWidget::setupUi() {
    QWidget* mainContainer = new QWidget(this);
    mainContainer->setObjectName("mainContainer");
    mainContainer->setGeometry(0, 0, 420, 540);

    // ── Title bar ──
    auto* titleBar = new QHBoxLayout();
    titleBar->setContentsMargins(0, 14, 22, 0);
    titleBar->addStretch();

    minBtn_ = new QPushButton(mainContainer);
    minBtn_->setObjectName("BtnMin");
    connect(minBtn_, &QPushButton::clicked, this, &QWidget::showMinimized);
    titleBar->addWidget(minBtn_);

    closeBtn_ = new QPushButton(mainContainer);
    closeBtn_->setObjectName("BtnClose");
    connect(closeBtn_, &QPushButton::clicked, this, &QWidget::close);
    titleBar->addWidget(closeBtn_);

    // ── Title ──
    titleLabel_ = new QLabel(QStringLiteral("\u6b22\u8fce\u56de\u6765"), mainContainer);
    titleLabel_->setObjectName("TitleLabel");
    titleLabel_->setAlignment(Qt::AlignCenter);

    // ── Status ──
    statusLabel_ = new QLabel(QStringLiteral("\u6b63\u5728\u8fde\u63a5\u670d\u52a1\u5668..."), mainContainer);
    statusLabel_->setObjectName("StatusLabel");
    statusLabel_->setAlignment(Qt::AlignCenter);

    // ── Inputs ──
    userEdit_ = new QLineEdit(mainContainer);
    userEdit_->setObjectName("InputField");
    userEdit_->setPlaceholderText(QStringLiteral("\u7528\u6237\u540d"));

    passEdit_ = new QLineEdit(mainContainer);
    passEdit_->setObjectName("InputField");
    passEdit_->setPlaceholderText(QStringLiteral("\u5bc6\u7801"));
    passEdit_->setEchoMode(QLineEdit::Password);
    connect(passEdit_, &QLineEdit::returnPressed, this, &LoginWidget::onLoginClicked);

    // ── Captcha ──
    captchaEdit_ = new QLineEdit(mainContainer);
    captchaEdit_->setObjectName("InputField");
    captchaEdit_->setPlaceholderText(QStringLiteral("\u9a8c\u8bc1\u7801\uff08\u53ef\u9009\uff09"));

    captchaBtn_ = new QPushButton(QStringLiteral("\u83b7\u53d6\u9a8c\u8bc1\u7801"), mainContainer);
    captchaBtn_->setObjectName("CaptchaButton");
    captchaBtn_->setFixedWidth(110);
    captchaBtn_->setEnabled(false);
    captchaBtn_->setCursor(Qt::PointingHandCursor);
    connect(captchaBtn_, &QPushButton::clicked, this, [this]() {
        if (loginInProgress_) return;
        QString u = userEdit_->text().trimmed();
        if (u.isEmpty()) { QMessageBox::warning(this, QStringLiteral("\u63d0\u793a"), QStringLiteral("\u8bf7\u5148\u8f93\u5165\u7528\u6237\u540d")); return; }
        captchaBtn_->setEnabled(false);
        captchaBtn_->setText(QStringLiteral("\u53d1\u9001\u4e2d..."));
        QJsonObject r; r["email"] = u + "@gomoku.local";
        QByteArray j = QJsonDocument(r).toJson(QJsonDocument::Compact);
        network_->sendPacket(1006, std::vector<uint8_t>(j.begin(), j.end()));
    });

    auto* capRow = new QHBoxLayout();
    capRow->setSpacing(10);
    capRow->addWidget(captchaEdit_);
    capRow->addWidget(captchaBtn_);

    // Captcha response
    connect(network_, &NetworkManager::packetReceived, this, [this, mainContainer](quint16 c, const QByteArray& b) {
        if (c != 1006) return;
        auto r = QJsonDocument::fromJson(b).object();
        if (r["code"].toInt() == 0) {
            captchaCode_ = r["verifyCode"].toString();
            captchaBtn_->setText(QStringLiteral("\u5df2\u53d1\u9001"));
            captchaBtn_->setEnabled(false);
            captchaBtn_->setStyleSheet("#CaptchaButton{color:#008080;border:1px solid #008080;background:rgba(0,128,128,0.06);font-weight:bold;border-radius:8px;height:46px;font-size:13px;}");
            auto* toast = new QLabel(QStringLiteral("\u9a8c\u8bc1\u7801: %1").arg(captchaCode_), mainContainer);
            toast->setAlignment(Qt::AlignCenter);
            toast->setStyleSheet("QLabel{background:#008080;color:white;font-size:22px;font-weight:bold;padding:10px 24px;border-radius:8px;}");
            toast->adjustSize();
            toast->move((mainContainer->width() - toast->width()) / 2, 56);
            toast->show();
            QTimer::singleShot(5000, toast, &QLabel::deleteLater);
        } else {
            captchaBtn_->setEnabled(true); captchaBtn_->setText(QStringLiteral("\u83b7\u53d6\u9a8c\u8bc1\u7801"));
            QMessageBox::warning(this, QStringLiteral("\u63d0\u793a"), r["message"].toString());
        }
    });

    // ── "Forgot Password?" link ──
    forgotBtn_ = new QPushButton(QStringLiteral("\u5fd8\u8bb0\u5bc6\u7801\uff1f"), mainContainer);
    forgotBtn_->setObjectName("LinkButton");
    forgotBtn_->setCursor(Qt::PointingHandCursor);
    forgotBtn_->setEnabled(false);
    connect(forgotBtn_, &QPushButton::clicked, this, &LoginWidget::onForgotPwd);

    // ── Login button ──
    loginBtn_ = new QPushButton(QStringLiteral("\u767b \u5f55"), mainContainer);
    loginBtn_->setObjectName("FormBtn");
    loginBtn_->setEnabled(false);
    loginBtn_->setCursor(Qt::PointingHandCursor);
    connect(loginBtn_, &QPushButton::pressed, this, [=]() { jellyPress(loginBtn_); });
    connect(loginBtn_, &QPushButton::released, this, [=]() { jellyRelease(loginBtn_); });
    connect(loginBtn_, &QPushButton::clicked, this, &LoginWidget::onLoginClicked);

    // ── Sign-up link ──
    QWidget* signUpRow = new QWidget(mainContainer);
    auto* signUpLayout = new QHBoxLayout(signUpRow);
    signUpLayout->setContentsMargins(0,0,0,0); signUpLayout->setSpacing(4);
    auto* signUpLabel = new QLabel(QStringLiteral("\u6ca1\u6709\u8d26\u53f7\uff1f"));
    signUpLabel->setStyleSheet("color:#8E8E93;font-size:13px;background:transparent;");
    signUpLayout->addStretch();
    signUpLayout->addWidget(signUpLabel);

    registerBtn_ = new QPushButton(QStringLiteral("\u6ce8\u518c"));
    registerBtn_->setObjectName("SignUpLink");
    registerBtn_->setCursor(Qt::PointingHandCursor);
    registerBtn_->setEnabled(false);
    connect(registerBtn_, &QPushButton::clicked, this, &LoginWidget::onRegisterClicked);
    signUpLayout->addWidget(registerBtn_);
    signUpLayout->addStretch();

    // ── Layout ──
    auto* content = new QVBoxLayout();
    content->setContentsMargins(36, 4, 36, 24);
    content->setSpacing(12);
    content->addLayout(titleBar);
    content->addWidget(titleLabel_);
    content->addWidget(statusLabel_);
    content->addSpacing(6);
    content->addWidget(userEdit_);
    content->addWidget(passEdit_);
    content->addLayout(capRow);
    content->addSpacing(2);
    content->addWidget(forgotBtn_, 0, Qt::AlignRight);
    content->addSpacing(4);
    content->addWidget(loginBtn_);
    content->addSpacing(4);
    content->addWidget(signUpRow);

    auto* containerLayout = new QVBoxLayout(mainContainer);
    containerLayout->setContentsMargins(0,0,0,0);
    containerLayout->addLayout(content);
    containerLayout->addStretch();

    auto* rl = new QVBoxLayout(this);
    rl->setContentsMargins(0,0,0,0);
    rl->addWidget(mainContainer);
}

// ============================================================================
// QSS 鈥?akshat-patel28 shared theme
// ============================================================================

void LoginWidget::applyQSS() {
    setStyleSheet(R"(
        * { font-family: "Segoe UI", "Microsoft YaHei", sans-serif; }
        QWidget#mainContainer { background-color: transparent; border-radius: 12px; }

        QPushButton#BtnClose, QPushButton#BtnMin {
            border-radius: 11px; min-width: 22px; max-width: 22px;
            min-height: 22px; max-height: 22px; border: 1px solid rgba(0,0,0,0.06);
        }
        QPushButton#BtnClose { background-color: #FF5F56; }
        QPushButton#BtnClose:hover { background-color: #FF3B30; }
        QPushButton#BtnMin { background-color: #007AFF; }
        QPushButton#BtnMin:hover { background-color: #0062CC; }

        QLabel#TitleLabel {
            font-size: 28px; font-weight: 700; color: #1D1D1F;
            padding: 4px 0 6px 0;
        }
        QLabel#StatusLabel {
            font-size: 12px; color: #8E8E93; padding: 0 0 4px 0;
        }

        QLineEdit#InputField {
            background: #ffffff; border: 1px solid #D1D1D6;
            border-radius: 8px; padding: 0 14px;
            font-size: 14px; color: #1D1D1F;
            min-height: 46px; max-height: 46px;
        }
        QLineEdit#InputField:focus { border: 2px solid #008080; padding: 0 13px; }
        QLineEdit#InputField::placeholder { color: #AEAEB2; }

        QPushButton#LinkButton {
            background: transparent; border: none;
            color: #008080; font-size: 13px; font-weight: 600;
        }
        QPushButton#LinkButton:hover { color: #006666; }

        QPushButton#FormBtn {
            background-color: #008080; color: #ffffff; border: none;
            border-radius: 8px; font-size: 16px; font-weight: 600;
            min-height: 48px; max-height: 48px;
        }
        QPushButton#FormBtn:hover { background-color: #006666; }
        QPushButton#FormBtn:pressed { background-color: #004c4c; }
        QPushButton#FormBtn:disabled { background-color: #b3d4d4; color: rgba(255,255,255,0.7); }

        QPushButton#CaptchaButton {
            background: #ffffff; color: #008080;
            border: 1px solid #008080; border-radius: 8px;
            font-size: 12px; font-weight: 600;
            min-height: 46px; max-height: 46px;
        }
        QPushButton#CaptchaButton:hover { background: rgba(0,128,128,0.06); }
        QPushButton#CaptchaButton:disabled { border-color: #ccc; color: #ccc; background: #f5f5f5; }

        QPushButton#SignUpLink {
            background: transparent; border: none;
            color: #008080; font-size: 13px; font-weight: 600; padding: 0;
        }
        QPushButton#SignUpLink:hover { text-decoration: underline; }
    )");
}

// ============================================================================
// Jelly animation
// ============================================================================

void LoginWidget::jellyPress(QPushButton* btn) {
    if (!btn || jellyTarget_) return;
    jellyTarget_ = btn; jellyBaseSize_ = btn->size();
    auto* a = new QPropertyAnimation(btn, "geometry", this);
    QRect g = btn->geometry();
    a->setDuration(80); a->setStartValue(g);
    a->setEndValue(QRect(g.x()+3, g.y()+3, g.width()-6, g.height()-6));
    a->setEasingCurve(QEasingCurve::InOutQuad);
    a->start(QAbstractAnimation::DeleteWhenStopped);
}

void LoginWidget::jellyRelease(QPushButton* btn) {
    if (!btn || btn != jellyTarget_) return;
    jellyTarget_ = nullptr;
    auto* a = new QPropertyAnimation(btn, "geometry", this);
    QRect g = btn->geometry();
    a->setDuration(320); a->setStartValue(g);
    a->setEndValue(QRect(g.x()-3, g.y()-3, jellyBaseSize_.width(), jellyBaseSize_.height()));
    a->setEasingCurve(QEasingCurve::OutBack);
    a->start(QAbstractAnimation::DeleteWhenStopped);
}

// ============================================================================
// Window drag + Network callbacks + Login + Reset
// ============================================================================

void LoginWidget::mousePressEvent(QMouseEvent* e) {
    if (e->button() == Qt::LeftButton) { dragPosition_ = e->globalPos() - frameGeometry().topLeft(); e->accept(); }
    QWidget::mousePressEvent(e);
}
void LoginWidget::mouseMoveEvent(QMouseEvent* e) {
    if (e->buttons() & Qt::LeftButton) { move(e->globalPos() - dragPosition_); e->accept(); }
}

void LoginWidget::onConnected() {
    statusLabel_->setText(QStringLiteral("\u52a0\u5bc6\u63e1\u624b\u4e2d..."));
    statusLabel_->setStyleSheet("font-size:12px;color:#FF9F0A;");
}
void LoginWidget::onHandshakeDone() {
    connected_ = true;
    statusLabel_->setText(QStringLiteral("\u5df2\u8fde\u63a5 \u00b7 \u8bf7\u8f93\u5165\u8d26\u53f7"));
    statusLabel_->setStyleSheet("font-size:12px;color:#34C759;");
    setInputsEnabled(true);
}
void LoginWidget::onDisconnected() {
    connected_ = false; loginInProgress_ = false;
    loginBtn_->setText(QStringLiteral("\u767b \u5f55"));
    statusLabel_->setText(QStringLiteral("\u8fde\u63a5\u65ad\u5f00\uff0c\u91cd\u8fde\u4e2d..."));
    statusLabel_->setStyleSheet("font-size:12px;color:#FF3B30;");
    setInputsEnabled(false);
    QTimer::singleShot(2000, this, [this]() { network_->connectToServer("192.168.84.129", 9527); });
}
void LoginWidget::onNetworkError(const QString& e) {
    statusLabel_->setText(e); statusLabel_->setStyleSheet("font-size:12px;color:#FF3B30;");
}

void LoginWidget::setInputsEnabled(bool en) {
    userEdit_->setEnabled(en); passEdit_->setEnabled(en); captchaEdit_->setEnabled(en);
    loginBtn_->setEnabled(en); registerBtn_->setEnabled(en);
    captchaBtn_->setEnabled(en); forgotBtn_->setEnabled(en);
}

void LoginWidget::onLoginClicked() {
    if (loginInProgress_) return;
    QString u = userEdit_->text().trimmed(), p = passEdit_->text();
    if (u.isEmpty() || p.isEmpty()) { QMessageBox::warning(this, QStringLiteral("\u63d0\u793a"), QStringLiteral("\u8bf7\u8f93\u5165\u7528\u6237\u540d\u548c\u5bc6\u7801")); return; }
    loginInProgress_ = true; loginBtn_->setEnabled(false); loginBtn_->setText(QStringLiteral("\u767b\u5f55\u4e2d..."));
    statusLabel_->setText(QStringLiteral("\u9a8c\u8bc1\u4e2d...")); statusLabel_->setStyleSheet("font-size:12px;color:#FF9F0A;");
    QJsonObject r; r["username"] = s_username = u; r["password"] = p;
    QString cc = captchaEdit_->text().trimmed(); if (!cc.isEmpty()) r["code"] = cc;
    QByteArray j = QJsonDocument(r).toJson(QJsonDocument::Compact);
    network_->sendPacket(1002, std::vector<uint8_t>(j.begin(), j.end()));
    QTimer::singleShot(30000, this, [this]() { if (loginInProgress_) { loginInProgress_ = false; loginBtn_->setEnabled(true); loginBtn_->setText(QStringLiteral("\u767b \u5f55")); statusLabel_->setText(QStringLiteral("\u767b\u5f55\u8d85\u65f6")); statusLabel_->setStyleSheet("font-size:12px;color:#FF3B30;"); }});
}

void LoginWidget::resetForReconnect() {
    connected_ = false; loginInProgress_ = false; s_username.clear();
    userEdit_->clear(); userEdit_->setEnabled(false);
    passEdit_->clear(); passEdit_->setEnabled(false);
    captchaEdit_->clear(); captchaEdit_->setEnabled(false); captchaCode_.clear();
    captchaBtn_->setText(QStringLiteral("\u83b7\u53d6\u9a8c\u8bc1\u7801")); captchaBtn_->setEnabled(false); captchaBtn_->setStyleSheet("");
    loginBtn_->setEnabled(false); loginBtn_->setText(QStringLiteral("\u767b \u5f55"));
    registerBtn_->setEnabled(false); forgotBtn_->setEnabled(false);
    statusLabel_->setText(QStringLiteral("\u91cd\u65b0\u8fde\u63a5\u4e2d...")); statusLabel_->setStyleSheet("font-size:12px;color:#8E8E93;");
    network_->disconnect();
    QTimer::singleShot(200, this, [this]() { network_->connectToServer("192.168.84.129", 9527); });
}

void LoginWidget::onRegisterClicked() {
    auto* reg = new RegisterWidget(network_);
    reg->setAttribute(Qt::WA_DeleteOnClose);
    connect(reg, &RegisterWidget::registerSuccess, this, [this](const QString& u) { userEdit_->setText(u); passEdit_->setFocus(); });
    reg->show();
}
void LoginWidget::onForgotPwd() {
    auto* fgt = new ForgotPwdWidget(network_);
    fgt->setAttribute(Qt::WA_DeleteOnClose);
    fgt->show();
}
