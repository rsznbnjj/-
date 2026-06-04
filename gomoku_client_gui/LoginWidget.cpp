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

    setWindowFlags(Qt::FramelessWindowHint | Qt::WindowMinimizeButtonHint);
    setAttribute(Qt::WA_TranslucentBackground);
    setFixedSize(500, 630);

    connect(network_, &NetworkManager::connected, this, &LoginWidget::onConnected);
    connect(network_, &NetworkManager::handshakeDone, this, &LoginWidget::onHandshakeDone);
    connect(network_, &NetworkManager::disconnected, this, &LoginWidget::onDisconnected);
    connect(network_, &NetworkManager::errorOccurred, this, &LoginWidget::onNetworkError);

    setupUi();
    applyQSS();

    // Auto-connect
    network_->setServerFingerprint("SHA256:9c454523bb13e9fdb164ddb7388164a8a58a94a3ec014f2274f63f25c27c927d");
    network_->connectToServer("192.168.84.129", 9527);
}

LoginWidget::~LoginWidget() {
    network_->disconnect();
}

// ============================================================================
// Paint — Mac frosted glass
// ============================================================================

void LoginWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    int w = width();
    int h = height();

    // ── 1. Mac desktop gradient background ──
    QLinearGradient desktopBg(0, 0, w, h);
    desktopBg.setColorAt(0.0, QColor("#e8edf2"));
    desktopBg.setColorAt(0.35, QColor("#dee4ec"));
    desktopBg.setColorAt(0.65, QColor("#d8e0e8"));
    desktopBg.setColorAt(1.0, QColor("#d2dce6"));
    QPainterPath bgPath;
    bgPath.addRoundedRect(QRectF(0, 0, w, h), 20, 20);
    p.fillPath(bgPath, desktopBg);

    // ── 2. Frosted glass container ──
    const int margin = 16;
    QRectF glassRect(margin, margin, w - 2 * margin, h - 2 * margin);

    // Shadow under glass
    for (int i = 3; i >= 0; --i) {
        QRectF shadowRect = glassRect.translated(0, 4 + i * 2);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(0, 0, 0, 6 + i * 5), 1));
        p.drawRoundedRect(shadowRect, 20, 20);
    }

    // Main glass fill — semi-transparent white
    QPainterPath glassPath;
    glassPath.addRoundedRect(glassRect, 20, 20);
    p.fillPath(glassPath, QColor(255, 255, 255, 56));  // rgba(255,255,255,0.22)

    // Glass border
    QPen glassBorder(QColor(255, 255, 255, 89), 1);   // rgba(255,255,255,0.35)
    p.setPen(glassBorder);
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(glassRect, 20, 20);

    // ── 3. Subtle inner highlight (top edge light) ──
    QLinearGradient highlight(glassRect.topLeft(), glassRect.topLeft() + QPointF(0, glassRect.height() * 0.4));
    highlight.setColorAt(0.0, QColor(255, 255, 255, 40));
    highlight.setColorAt(1.0, QColor(255, 255, 255, 0));
    QPainterPath highlightPath;
    highlightPath.addRoundedRect(glassRect, 20, 20);
    p.fillPath(highlightPath, highlight);
}

// ============================================================================
// UI
// ============================================================================

void LoginWidget::setupUi() {
    // Frosted glass container — transparent bg, positioned over the painted glass rect
    QWidget* mainContainer = new QWidget(this);
    mainContainer->setObjectName("mainContainer");
    mainContainer->setGeometry(16, 16, 468, 598);

    // ── Title bar (window controls) ──
    closeBtn_ = new QPushButton(mainContainer);
    closeBtn_->setObjectName("BtnClose");
    closeBtn_->setToolTip(QStringLiteral("\u5173\u95ed"));
    connect(closeBtn_, &QPushButton::clicked, this, &QWidget::close);

    minBtn_ = new QPushButton(mainContainer);
    minBtn_->setObjectName("BtnMin");
    minBtn_->setToolTip(QStringLiteral("\u6700\u5c0f\u5316"));
    connect(minBtn_, &QPushButton::clicked, this, &QWidget::showMinimized);

    auto* titleBar = new QHBoxLayout();
    titleBar->setContentsMargins(0, 18, 20, 0);
    titleBar->setSpacing(10);
    titleBar->addStretch();
    titleBar->addWidget(minBtn_);
    titleBar->addWidget(closeBtn_);

    // ── Title ──
    titleLabel_ = new QLabel(QStringLiteral("\u4e94\u5b50\u68cb"), mainContainer);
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
    captchaBtn_->setFixedWidth(130);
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
    capRow->setSpacing(12);
    capRow->addWidget(captchaEdit_);
    capRow->addWidget(captchaBtn_);

    // Captcha response handler
    connect(network_, &NetworkManager::packetReceived, this, [this, mainContainer](quint16 c, const QByteArray& b) {
        if (c == 1006) {
            auto r = QJsonDocument::fromJson(b).object();
            if (r["code"].toInt() == 0) {
                captchaCode_ = r["verifyCode"].toString();
                captchaBtn_->setText(QStringLiteral("\u5df2\u53d1\u9001"));
                captchaBtn_->setEnabled(false);
                captchaBtn_->setStyleSheet(
                    "#CaptchaButton{color:#34C759;border-color:#34C759;background:rgba(52,199,89,0.08);font-weight:bold;"
                    "border-radius:10px;height:44px;font-size:14px;}");
                auto* toast = new QLabel(QString(QStringLiteral("\u9a8c\u8bc1\u7801: %1")).arg(captchaCode_), mainContainer);
                toast->setAlignment(Qt::AlignCenter);
                toast->setStyleSheet(
                    "QLabel{background:#007AFF;color:white;font-size:24px;font-weight:bold;"
                    "padding:12px 28px;border-radius:8px;}");
                toast->adjustSize();
                toast->move((mainContainer->width() - toast->width()) / 2, 60);
                toast->show();
                QTimer::singleShot(5000, toast, &QLabel::deleteLater);
            } else {
                captchaBtn_->setEnabled(true);
                captchaBtn_->setText(QStringLiteral("\u83b7\u53d6\u9a8c\u8bc1\u7801"));
                QMessageBox::warning(this, QStringLiteral("\u63d0\u793a"), r["message"].toString());
            }
        }
    });

    // ── Buttons ──
    loginBtn_ = new QPushButton(QStringLiteral("\u767b  \u5f55"), mainContainer);
    loginBtn_->setObjectName("LoginButton");
    loginBtn_->setEnabled(false);
    loginBtn_->setCursor(Qt::PointingHandCursor);
    connect(loginBtn_, &QPushButton::pressed, this, [this]() { jellyPress(loginBtn_); });
    connect(loginBtn_, &QPushButton::released, this, [this]() { jellyRelease(loginBtn_); });
    connect(loginBtn_, &QPushButton::clicked, this, &LoginWidget::onLoginClicked);

    registerBtn_ = new QPushButton(QStringLiteral("\u6ce8\u518c\u8d26\u53f7"), mainContainer);
    registerBtn_->setObjectName("RegisterButton");
    registerBtn_->setEnabled(false);
    registerBtn_->setCursor(Qt::PointingHandCursor);
    connect(registerBtn_, &QPushButton::pressed, this, [this]() { jellyPress(registerBtn_); });
    connect(registerBtn_, &QPushButton::released, this, [this]() { jellyRelease(registerBtn_); });
    connect(registerBtn_, &QPushButton::clicked, this, &LoginWidget::onRegisterClicked);

    auto* btnRow = new QHBoxLayout();
    btnRow->setSpacing(14);
    btnRow->addWidget(loginBtn_);
    btnRow->addWidget(registerBtn_);

    forgotBtn_ = new QPushButton(QStringLiteral("\u5fd8\u8bb0\u5bc6\u7801\uff1f"), mainContainer);
    forgotBtn_->setObjectName("LinkButton");
    forgotBtn_->setCursor(Qt::PointingHandCursor);
    forgotBtn_->setEnabled(false);
    connect(forgotBtn_, &QPushButton::clicked, this, &LoginWidget::onForgotPwd);

    // ── Layout ──
    auto* content = new QVBoxLayout();
    content->setContentsMargins(44, 8, 44, 40);
    content->setSpacing(18);
    content->addWidget(titleLabel_);
    content->addWidget(statusLabel_);
    content->addSpacing(6);
    content->addWidget(userEdit_);
    content->addWidget(passEdit_);
    content->addLayout(capRow);
    content->addSpacing(8);
    content->addLayout(btnRow);
    content->addWidget(forgotBtn_, 0, Qt::AlignCenter);

    auto* containerLayout = new QVBoxLayout(mainContainer);
    containerLayout->setContentsMargins(0, 0, 0, 0);
    containerLayout->addLayout(titleBar);
    containerLayout->addLayout(content);
    containerLayout->addStretch();

    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(16, 16, 16, 16);
    rootLayout->addWidget(mainContainer);
}

// ============================================================================
// QSS — Mac frosted glass style
// ============================================================================

void LoginWidget::applyQSS() {
    setStyleSheet(R"(
        * {
            font-family: -apple-system, "Segoe UI", "Microsoft YaHei", sans-serif;
        }

        QWidget#mainContainer {
            background-color: transparent;
        }

        /* ── Window controls 22px circles ── */
        QPushButton#BtnClose, QPushButton#BtnMin {
            border-radius: 11px;
            min-width: 22px;
            max-width: 22px;
            min-height: 22px;
            max-height: 22px;
            border: 1px solid rgba(0,0,0,0.06);
        }
        QPushButton#BtnClose {
            background-color: #FF5F56;
        }
        QPushButton#BtnClose:hover {
            background-color: #FF3B30;
        }
        QPushButton#BtnMin {
            background-color: #007AFF;
        }
        QPushButton#BtnMin:hover {
            background-color: #0062CC;
        }

        /* ── Title (52px) ── */
        QLabel#TitleLabel {
            font-size: 52px;
            font-weight: 500;
            color: #1D1D1F;
            padding: 4px 0;
        }

        /* ── Status (22px green) ── */
        QLabel#StatusLabel {
            font-size: 22px;
            color: #34C759;
        }

        /* ── Input fields (58px height, semi-transparent) ── */
        QLineEdit#InputField {
            background: rgba(255,255,255,0.35);
            border: 1px solid rgba(0,0,0,0.12);
            border-radius: 12px;
            padding: 0 20px;
            font-size: 20px;
            color: #1D1D1F;
            min-height: 58px;
            max-height: 58px;
            selection-background-color: #007AFF;
        }
        QLineEdit#InputField:focus {
            border: 2px solid #007AFF;
            padding: 0 19px;
            background: rgba(255,255,255,0.45);
        }
        QLineEdit#InputField:disabled {
            background: rgba(242,242,247,0.5);
            color: #C7C7CC;
        }

        /* ── Login button (58px, full blue) ── */
        QPushButton#LoginButton {
            background-color: #007AFF;
            color: #FFFFFF;
            border: none;
            border-radius: 12px;
            font-size: 22px;
            font-weight: 500;
            min-height: 58px;
            max-height: 58px;
        }
        QPushButton#LoginButton:hover {
            background-color: #0062CC;
        }
        QPushButton#LoginButton:pressed {
            background-color: #0052AA;
        }
        QPushButton#LoginButton:disabled {
            background-color: rgba(176,212,255,0.6);
            color: rgba(255,255,255,0.7);
        }

        /* ── Register button (58px, frosted) ── */
        QPushButton#RegisterButton {
            background: rgba(255,255,255,0.38);
            color: #1D1D1F;
            border: 1px solid rgba(0,0,0,0.10);
            border-radius: 12px;
            font-size: 22px;
            font-weight: 500;
            min-height: 58px;
            max-height: 58px;
        }
        QPushButton#RegisterButton:hover {
            background: rgba(255,255,255,0.55);
        }
        QPushButton#RegisterButton:pressed {
            background: rgba(255,255,255,0.30);
        }
        QPushButton#RegisterButton:disabled {
            color: #C7C7CC;
            border-color: rgba(0,0,0,0.05);
            background: rgba(248,248,250,0.5);
        }

        /* ── Captcha button (44px, frosted) ── */
        QPushButton#CaptchaButton {
            background: rgba(255,255,255,0.38);
            color: #1D1D1F;
            border: 1px solid rgba(0,0,0,0.10);
            border-radius: 10px;
            font-size: 14px;
            min-height: 44px;
            max-height: 44px;
        }
        QPushButton#CaptchaButton:hover {
            background: rgba(255,255,255,0.55);
        }
        QPushButton#CaptchaButton:disabled {
            color: #C7C7CC;
            border-color: rgba(0,0,0,0.05);
            background: rgba(248,248,250,0.5);
        }

        /* ── Forgot password link (22px, blue) ── */
        QPushButton#LinkButton {
            background-color: transparent;
            color: #007AFF;
            font-size: 22px;
            border: none;
            padding: 4px 0;
        }
        QPushButton#LinkButton:hover {
            color: #0062CC;
        }
        QPushButton#LinkButton:disabled {
            color: #C7C7CC;
        }
    )");
}

// ============================================================================
// Jelly button animation (cubic-bezier spring)
// ============================================================================

void LoginWidget::jellyPress(QPushButton* btn) {
    if (!btn || jellyTarget_) return;
    jellyTarget_ = btn;
    jellyBaseSize_ = btn->size();

    QPropertyAnimation* anim = new QPropertyAnimation(btn, "geometry", this);
    QRect geo = btn->geometry();
    QRect shrunk(geo.x() + 3, geo.y() + 3, geo.width() - 6, geo.height() - 6);
    anim->setDuration(80);
    anim->setStartValue(geo);
    anim->setEndValue(shrunk);
    anim->setEasingCurve(QEasingCurve::InOutQuad);
    anim->start(QAbstractAnimation::DeleteWhenStopped);
}

void LoginWidget::jellyRelease(QPushButton* btn) {
    if (!btn || btn != jellyTarget_) return;
    jellyTarget_ = nullptr;

    QPropertyAnimation* anim = new QPropertyAnimation(btn, "geometry", this);
    QRect geo = btn->geometry();
    QRect restored(geo.x() - 3, geo.y() - 3, jellyBaseSize_.width(), jellyBaseSize_.height());
    anim->setDuration(320);
    anim->setStartValue(geo);
    anim->setEndValue(restored);
    // Apple spring curve: cubic-bezier(0.175, 0.885, 0.32, 1.275)
    anim->setEasingCurve(QEasingCurve::OutBack);
    anim->start(QAbstractAnimation::DeleteWhenStopped);
}

// ============================================================================
// Window dragging
// ============================================================================

void LoginWidget::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        dragPosition_ = event->globalPos() - frameGeometry().topLeft();
        event->accept();
    }
    QWidget::mousePressEvent(event);
}

void LoginWidget::mouseMoveEvent(QMouseEvent* event) {
    if (event->buttons() & Qt::LeftButton) {
        move(event->globalPos() - dragPosition_);
        event->accept();
    }
}

// ============================================================================
// Network callbacks
// ============================================================================

void LoginWidget::onConnected() {
    statusLabel_->setText(QStringLiteral("\u6b63\u5728\u52a0\u5bc6\u63e1\u624b..."));
    statusLabel_->setStyleSheet("font-size: 22px; color: #FF9F0A;");
}

void LoginWidget::onHandshakeDone() {
    connected_ = true;
    statusLabel_->setText(QStringLiteral("\u5df2\u8fde\u63a5 \u00b7 \u8bf7\u8f93\u5165\u8d26\u53f7\u5bc6\u7801"));
    statusLabel_->setStyleSheet("font-size: 22px; color: #34C759;");
    setInputsEnabled(true);
    loginBtn_->setEnabled(true);
    registerBtn_->setEnabled(true);
    captchaBtn_->setEnabled(true);
    forgotBtn_->setEnabled(true);
}

void LoginWidget::onDisconnected() {
    connected_ = false;
    loginInProgress_ = false;
    loginBtn_->setEnabled(false);
    loginBtn_->setText(QStringLiteral("\u767b  \u5f55"));
    statusLabel_->setText(QStringLiteral("\u8fde\u63a5\u65ad\u5f00\uff0c2\u79d2\u540e\u91cd\u8fde..."));
    statusLabel_->setStyleSheet("font-size: 22px; color: #FF3B30;");
    setInputsEnabled(false);
    QTimer::singleShot(2000, this, [this]() {
        network_->connectToServer("192.168.84.129", 9527);
    });
}

void LoginWidget::onNetworkError(const QString& err) {
    statusLabel_->setText(QStringLiteral("\u7f51\u7edc\u9519\u8bef: ") + err);
    statusLabel_->setStyleSheet("font-size: 22px; color: #FF3B30;");
}

void LoginWidget::setInputsEnabled(bool en) {
    userEdit_->setEnabled(en); passEdit_->setEnabled(en);
    captchaEdit_->setEnabled(en);
    loginBtn_->setEnabled(en); registerBtn_->setEnabled(en);
    captchaBtn_->setEnabled(en); forgotBtn_->setEnabled(en);
}

// ============================================================================
// Login
// ============================================================================

void LoginWidget::onLoginClicked() {
    if (loginInProgress_) return;
    QString user = userEdit_->text().trimmed();
    QString pass = passEdit_->text();

    if (user.isEmpty() && pass.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("\u8f93\u5165\u63d0\u793a"),
                             QStringLiteral("\u7528\u6237\u540d\u548c\u5bc6\u7801\u5747\u4e0d\u80fd\u4e3a\u7a7a\uff0c\u8bf7\u586b\u5199\u5b8c\u6574\uff01"));
        return;
    }
    if (user.isEmpty()) { QMessageBox::warning(this, QStringLiteral("\u8f93\u5165\u63d0\u793a"),
                                                QStringLiteral("\u7528\u6237\u540d\u4e0d\u80fd\u4e3a\u7a7a\uff01"));
        userEdit_->setFocus(); return;
    }
    if (pass.isEmpty()) { QMessageBox::warning(this, QStringLiteral("\u8f93\u5165\u63d0\u793a"),
                                                QStringLiteral("\u5bc6\u7801\u4e0d\u80fd\u4e3a\u7a7a\uff01"));
        passEdit_->setFocus(); return;
    }

    loginInProgress_ = true;
    loginBtn_->setEnabled(false);
    loginBtn_->setText(QStringLiteral("\u767b\u5f55\u4e2d..."));
    statusLabel_->setText(QStringLiteral("\u6b63\u5728\u767b\u5f55..."));
    statusLabel_->setStyleSheet("font-size: 22px; color: #FF9F0A;");

    QJsonObject req;
    req["username"] = s_username = user;
    req["password"] = pass;
    QString code = captchaEdit_->text().trimmed();
    if (!code.isEmpty()) req["code"] = code;
    QByteArray json = QJsonDocument(req).toJson(QJsonDocument::Compact);
    network_->sendPacket(1002, std::vector<uint8_t>(json.begin(), json.end()));

    QTimer::singleShot(30000, this, [this]() {
        if (loginInProgress_) {
            loginInProgress_ = false;
            loginBtn_->setEnabled(true);
            loginBtn_->setText(QStringLiteral("\u767b  \u5f55"));
            statusLabel_->setText(QStringLiteral("\u767b\u5f55\u8d85\u65f6\uff0c\u8bf7\u91cd\u8bd5"));
            statusLabel_->setStyleSheet("font-size: 22px; color: #FF3B30;");
        }
    });
}

// ============================================================================
// Reset after logout
// ============================================================================

void LoginWidget::resetForReconnect() {
    connected_ = false;
    loginInProgress_ = false;
    s_username.clear();
    userEdit_->clear();
    userEdit_->setEnabled(false);
    passEdit_->clear();
    passEdit_->setEnabled(false);
    captchaEdit_->clear();
    captchaEdit_->setEnabled(false);
    captchaCode_.clear();
    captchaBtn_->setText(QStringLiteral("\u83b7\u53d6\u9a8c\u8bc1\u7801"));
    captchaBtn_->setEnabled(false);
    captchaBtn_->setStyleSheet("");
    loginBtn_->setEnabled(false);
    loginBtn_->setText(QStringLiteral("\u767b  \u5f55"));
    registerBtn_->setEnabled(false);
    forgotBtn_->setEnabled(false);
    statusLabel_->setText(QStringLiteral("\u6b63\u5728\u8fde\u63a5\u670d\u52a1\u5668..."));
    statusLabel_->setStyleSheet("font-size: 22px; color: #8E8E93;");
    network_->disconnect();
    QTimer::singleShot(200, this, [this]() {
        network_->connectToServer("192.168.84.129", 9527);
    });
}

// ============================================================================
// Register / Forgot password
// ============================================================================

void LoginWidget::onRegisterClicked() {
    auto* reg = new RegisterWidget(network_);
    reg->setWindowFlags(Qt::Window);
    reg->setAttribute(Qt::WA_DeleteOnClose);
    connect(reg, &RegisterWidget::registerSuccess, this, [this](const QString& user) {
        userEdit_->setText(user);
        passEdit_->setFocus();
    });
    reg->show();
}

void LoginWidget::onForgotPwd() {
    auto* fgt = new ForgotPwdWidget(network_);
    fgt->setWindowFlags(Qt::Window);
    fgt->setAttribute(Qt::WA_DeleteOnClose);
    fgt->show();
}
