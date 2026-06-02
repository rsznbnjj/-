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
#include <QGraphicsDropShadowEffect>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <QPushButton>
#include <QtMath>
#include <QRandomGenerator>
#include <QPropertyAnimation>

LoginWidget* LoginWidget::s_instance = nullptr;
QString LoginWidget::s_username;

LoginWidget::LoginWidget(QWidget* parent) : QWidget(parent) {
    s_instance = this;
    network_ = new NetworkManager(this);

    setWindowFlags(Qt::FramelessWindowHint | Qt::WindowMinimizeButtonHint);
    setAttribute(Qt::WA_TranslucentBackground);
    setFixedSize(420, 540);

    connect(network_, &NetworkManager::connected, this, &LoginWidget::onConnected);
    connect(network_, &NetworkManager::handshakeDone, this, &LoginWidget::onHandshakeDone);
    connect(network_, &NetworkManager::disconnected, this, &LoginWidget::onDisconnected);
    connect(network_, &NetworkManager::errorOccurred, this, &LoginWidget::onNetworkError);

    setupUi();
    applyQSS();

    // ── Background animation timer (30 fps) ──
    animTimer_ = new QTimer(this);
    connect(animTimer_, &QTimer::timeout, this, &LoginWidget::onAnimTick);
    animTimer_->start(33);

    // ── Ripple animation timer (60 fps) ──
    rippleTimer_ = new QTimer(this);
    connect(rippleTimer_, &QTimer::timeout, this, &LoginWidget::advanceRipple);

    initParticles();

    // Auto-connect
    network_->setServerFingerprint("SHA256:9c454523bb13e9fdb164ddb7388164a8a58a94a3ec014f2274f63f25c27c927d");
    network_->connectToServer("192.168.84.129", 9527);
}

LoginWidget::~LoginWidget() {
    network_->disconnect();
}

// ============================================================================
// Particles
// ============================================================================

void LoginWidget::initParticles() {
    particles_.reserve(20);
    auto* rng = QRandomGenerator::global();
    for (int i = 0; i < 20; ++i) {
        Particle p;
        p.x = static_cast<float>(rng->bounded(420));
        p.y = static_cast<float>(rng->bounded(540));
        p.speedY = -0.15f - static_cast<float>(rng->bounded(256)) / 1024.f;
        p.speedX = (static_cast<float>(rng->bounded(512)) - 256.f) / 2560.f;
        p.size = 2.f + static_cast<float>(rng->bounded(40)) / 10.f;
        p.opacity = 0.08f + static_cast<float>(rng->bounded(170)) / 1000.f;
        particles_.append(p);
    }
}

// ============================================================================
// Animation tick
// ============================================================================

void LoginWidget::onAnimTick() {
    gradientShift_ += 0.003f;
    if (gradientShift_ > 1.f) gradientShift_ -= 1.f;

    // Update particles
    for (auto& p : particles_) {
        p.x += p.speedX;
        p.y += p.speedY;
        // Wrap around
        if (p.y < -10) {
            p.y = 540 + 10;
            p.x = static_cast<float>(QRandomGenerator::global()->bounded(420));
        }
        if (p.x < -10) p.x = 430;
        if (p.x > 430) p.x = -10;
    }

    update();  // trigger paintEvent
}

// ============================================================================
// Paint — animated background
// ============================================================================

void LoginWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    // Clip to rounded rect matching mainContainer
    QPainterPath clip;
    clip.addRoundedRect(QRectF(16, 16, 388, 508), 14, 14);
    p.setClipPath(clip);

    drawBackground(p);
    drawParticles(p);
    if (rippleActive_) drawRipple(p);
}

void LoginWidget::drawBackground(QPainter& p) {
    int w = 420, h = 540;

    // Smooth gradient colors — aurora-like
    float s = gradientShift_;
    auto c1 = QColor::fromHslF(fmod(s + 0.00f, 1.f), 0.25f, 0.85f);    // soft blue-ish
    auto c2 = QColor::fromHslF(fmod(s + 0.15f, 1.f), 0.20f, 0.90f);    // light lavender
    auto c3 = QColor::fromHslF(fmod(s + 0.35f, 1.f), 0.15f, 0.92f);    // warm peach
    auto c4 = QColor::fromHslF(fmod(s + 0.50f, 1.f), 0.22f, 0.88f);    // soft teal

    // Multi-point gradient
    QLinearGradient bg(0, 0, w, h);
    bg.setColorAt(0.0, c1);
    bg.setColorAt(0.35, c2);
    bg.setColorAt(0.65, c3);
    bg.setColorAt(1.0, c4);

    p.fillRect(16, 16, 388, 508, bg);

    // Subtle diagonal light overlay
    QLinearGradient light(QPointF(0, 0), QPointF(w * 0.7, h * 0.5));
    light.setColorAt(0.0, QColor(255, 255, 255, 30));
    light.setColorAt(0.5, QColor(255, 255, 255, 0));
    p.fillRect(16, 16, 388, 508, light);
}

void LoginWidget::drawParticles(QPainter& p) {
    for (const auto& pt : particles_) {
        float px = 16 + pt.x;
        float py = 16 + pt.y;
        QColor pc(255, 255, 255, static_cast<int>(pt.opacity * 255));
        p.setBrush(pc);
        p.setPen(Qt::NoPen);
        p.drawEllipse(QPointF(px, py), pt.size, pt.size);
    }
}

// ============================================================================
// Ripple
// ============================================================================

void LoginWidget::startRipple(const QPoint& localPos) {
    ripple_.cx = static_cast<float>(localPos.x());
    ripple_.cy = static_cast<float>(localPos.y());
    ripple_.radius = 0.f;
    ripple_.maxRadius = 200.f;
    ripple_.opacity = 0.5f;
    rippleActive_ = true;
    rippleTimer_->start(16);  // ~60fps
}

void LoginWidget::advanceRipple() {
    const float step = 12.f;
    ripple_.radius += step;
    ripple_.opacity -= 0.025f;
    if (ripple_.radius >= ripple_.maxRadius || ripple_.opacity <= 0.f) {
        rippleTimer_->stop();
        rippleActive_ = false;
    }
    update();
}

void LoginWidget::drawRipple(QPainter& p) {
    QRadialGradient g(ripple_.cx, ripple_.cy, ripple_.radius);
    g.setColorAt(0.0, QColor(255, 255, 255, static_cast<int>(ripple_.opacity * 180)));
    g.setColorAt(0.7, QColor(255, 255, 255, static_cast<int>(ripple_.opacity * 60)));
    g.setColorAt(1.0, QColor(255, 255, 255, 0));
    p.setBrush(g);
    p.setPen(Qt::NoPen);
    p.drawEllipse(QPointF(ripple_.cx, ripple_.cy), ripple_.radius, ripple_.radius);
}

QPushButton* LoginWidget::targetButtonAt(const QPoint& pos) {
    if (loginBtn_ && loginBtn_->geometry().contains(pos)) return loginBtn_;
    return nullptr;
}

// ============================================================================
// UI
// ============================================================================

void LoginWidget::setupUi() {
    QWidget* mainContainer = new QWidget(this);
    mainContainer->setObjectName("mainContainer");

    QGraphicsDropShadowEffect* shadow = new QGraphicsDropShadowEffect(this);
    shadow->setOffset(0, 8);
    shadow->setColor(QColor(0, 0, 0, 55));
    shadow->setBlurRadius(32);
    mainContainer->setGraphicsEffect(shadow);

    // ── Title bar ──
    closeBtn_ = new QPushButton(mainContainer);
    closeBtn_->setObjectName("BtnClose");
    closeBtn_->setToolTip(QStringLiteral("\u5173\u95ed"));
    connect(closeBtn_, &QPushButton::clicked, this, &QWidget::close);

    minBtn_ = new QPushButton(mainContainer);
    minBtn_->setObjectName("BtnMin");
    minBtn_->setToolTip(QStringLiteral("\u6700\u5c0f\u5316"));
    connect(minBtn_, &QPushButton::clicked, this, &QWidget::showMinimized);

    auto* titleBar = new QHBoxLayout();
    titleBar->setContentsMargins(0, 14, 16, 0);
    titleBar->setSpacing(8);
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
    userEdit_->setPlaceholderText(QStringLiteral("\u7528\u6237\u540d"));

    passEdit_ = new QLineEdit(mainContainer);
    passEdit_->setPlaceholderText(QStringLiteral("\u5bc6\u7801"));
    passEdit_->setEchoMode(QLineEdit::Password);
    connect(passEdit_, &QLineEdit::returnPressed, this, &LoginWidget::onLoginClicked);

    // ── Captcha ──
    captchaEdit_ = new QLineEdit(mainContainer);
    captchaEdit_->setPlaceholderText(QStringLiteral("\u9a8c\u8bc1\u7801\uff08\u53ef\u9009\uff09"));

    captchaBtn_ = new QPushButton(QStringLiteral("\u83b7\u53d6\u9a8c\u8bc1\u7801"), mainContainer);
    captchaBtn_->setObjectName("SecondaryButton");
    captchaBtn_->setFixedWidth(110);
    captchaBtn_->setEnabled(false);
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

    // Listen for captcha response
    connect(network_, &NetworkManager::packetReceived, this, [this, mainContainer](quint16 c, const QByteArray& b) {
        if (c == 1006) {
            auto r = QJsonDocument::fromJson(b).object();
            if (r["code"].toInt() == 0) {
                captchaCode_ = r["verifyCode"].toString();
                captchaBtn_->setText(QStringLiteral("\u5df2\u53d1\u9001"));
                captchaBtn_->setEnabled(false);
                captchaBtn_->setStyleSheet(
                    "QPushButton{color:green;border-color:green;background:#F6FFED;font-weight:bold;}");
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
    connect(loginBtn_, &QPushButton::pressed, this, &LoginWidget::onLoginBtnPressed);
    connect(loginBtn_, &QPushButton::released, this, &LoginWidget::onLoginBtnReleased);
    connect(loginBtn_, &QPushButton::clicked, this, &LoginWidget::onLoginClicked);

    registerBtn_ = new QPushButton(QStringLiteral("\u6ce8\u518c\u8d26\u53f7"), mainContainer);
    registerBtn_->setObjectName("SecondaryButton");
    registerBtn_->setEnabled(false);
    registerBtn_->setCursor(Qt::PointingHandCursor);
    connect(registerBtn_, &QPushButton::clicked, this, &LoginWidget::onRegisterClicked);

    auto* btnRow = new QHBoxLayout();
    btnRow->setSpacing(12);
    btnRow->addWidget(loginBtn_);
    btnRow->addWidget(registerBtn_);

    forgotBtn_ = new QPushButton(QStringLiteral("\u5fd8\u8bb0\u5bc6\u7801\uff1f"), mainContainer);
    forgotBtn_->setObjectName("LinkButton");
    forgotBtn_->setCursor(Qt::PointingHandCursor);
    forgotBtn_->setEnabled(false);
    connect(forgotBtn_, &QPushButton::clicked, this, &LoginWidget::onForgotPwd);

    // ── Layout ──
    auto* content = new QVBoxLayout();
    content->setContentsMargins(40, 8, 40, 36);
    content->setSpacing(16);
    content->addWidget(titleLabel_);
    content->addWidget(statusLabel_);
    content->addSpacing(4);
    content->addWidget(userEdit_);
    content->addWidget(passEdit_);
    content->addLayout(capRow);
    content->addSpacing(6);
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
// Apple QSS
// ============================================================================

void LoginWidget::applyQSS() {
    setStyleSheet(R"(
        * {
            font-family: -apple-system, "Segoe UI", "Microsoft YaHei", sans-serif;
        }

        QWidget#mainContainer {
            background-color: rgba(245,245,247,0.92);
            border-radius: 14px;
        }

        QPushButton#BtnClose, QPushButton#BtnMin {
            border-radius: 6px;
            min-width: 12px;
            max-width: 12px;
            min-height: 12px;
            max-height: 12px;
            border: 1px solid rgba(0,0,0,0.08);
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

        QLabel#TitleLabel {
            font-size: 26px;
            font-weight: 700;
            color: #1D1D1F;
            padding: 2px 0;
        }

        QLabel#StatusLabel {
            font-size: 13px;
            color: #8E8E93;
        }

        QLineEdit {
            background-color: rgba(255,255,255,0.85);
            border: 1px solid #D1D1D6;
            border-radius: 8px;
            padding: 10px 14px;
            font-size: 14px;
            color: #1D1D1F;
            min-height: 20px;
            selection-background-color: #007AFF;
        }
        QLineEdit:focus {
            border: 2px solid #007AFF;
            padding: 9px 13px;
        }
        QLineEdit:disabled {
            background-color: rgba(242,242,247,0.8);
            color: #C7C7CC;
        }

        QPushButton#LoginButton {
            background-color: #007AFF;
            color: #FFFFFF;
            border: none;
            border-radius: 8px;
            font-size: 15px;
            font-weight: 600;
            padding: 11px 0;
            min-height: 20px;
        }
        QPushButton#LoginButton:hover {
            background-color: #0062CC;
        }
        QPushButton#LoginButton:pressed {
            background-color: #0052AA;
        }
        QPushButton#LoginButton:disabled {
            background-color: rgba(176,212,255,0.6);
        }

        QPushButton#SecondaryButton {
            background-color: rgba(255,255,255,0.85);
            color: #1D1D1F;
            border: 1px solid #D1D1D6;
            border-radius: 8px;
            font-size: 14px;
            padding: 10px 0;
            min-height: 20px;
        }
        QPushButton#SecondaryButton:hover {
            background-color: rgba(242,242,247,0.9);
        }
        QPushButton#SecondaryButton:pressed {
            background-color: rgba(229,229,234,0.9);
        }
        QPushButton#SecondaryButton:disabled {
            color: #C7C7CC;
            border-color: #E8E8E8;
            background-color: rgba(248,248,250,0.7);
        }

        QPushButton#LinkButton {
            background-color: transparent;
            color: #007AFF;
            font-size: 13px;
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

    loginBtn_->setObjectName("LoginButton");
    registerBtn_->setObjectName("SecondaryButton");
    captchaBtn_->setObjectName("SecondaryButton");
    forgotBtn_->setObjectName("LinkButton");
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
// Button animations
// ============================================================================

void LoginWidget::onLoginBtnPressed() {
    if (loginBtnPressed_) return;
    loginBtnPressed_ = true;

    // Scale down animation
    QPropertyAnimation* scaleDown = new QPropertyAnimation(loginBtn_, "geometry", this);
    scaleDown->setDuration(80);
    QRect geo = loginBtn_->geometry();
    QRect shrunk(geo.x() + 2, geo.y() + 2, geo.width() - 4, geo.height() - 4);
    scaleDown->setStartValue(geo);
    scaleDown->setEndValue(shrunk);
    scaleDown->setEasingCurve(QEasingCurve::InOutQuad);
    scaleDown->start(QAbstractAnimation::DeleteWhenStopped);

    // Ripple at center of button
    QPoint btnCenter = loginBtn_->mapTo(this, loginBtn_->rect().center());
    startRipple(btnCenter);
}

void LoginWidget::onLoginBtnReleased() {
    if (!loginBtnPressed_) return;
    loginBtnPressed_ = false;

    QPropertyAnimation* scaleUp = new QPropertyAnimation(loginBtn_, "geometry", this);
    scaleUp->setDuration(100);
    QRect geo = loginBtn_->geometry();
    QRect restored(geo.x() - 2, geo.y() - 2, geo.width() + 4, geo.height() + 4);
    scaleUp->setStartValue(geo);
    scaleUp->setEndValue(restored);
    scaleUp->setEasingCurve(QEasingCurve::OutBack);
    scaleUp->start(QAbstractAnimation::DeleteWhenStopped);
}

// ============================================================================
// Network callbacks
// ============================================================================

void LoginWidget::onConnected() {
    statusLabel_->setText(QStringLiteral("\u6b63\u5728\u52a0\u5bc6\u63e1\u624b..."));
    statusLabel_->setStyleSheet("font-size: 13px; color: #FF9F0A;");
}

void LoginWidget::onHandshakeDone() {
    connected_ = true;
    statusLabel_->setText(QStringLiteral("\u5df2\u8fde\u63a5 \u00b7 \u8bf7\u8f93\u5165\u8d26\u53f7\u5bc6\u7801"));
    statusLabel_->setStyleSheet("font-size: 13px; color: #34C759;");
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
    statusLabel_->setStyleSheet("font-size: 13px; color: #FF3B30;");
    setInputsEnabled(false);
    QTimer::singleShot(2000, this, [this]() {
        network_->connectToServer("192.168.84.129", 9527);
    });
}

void LoginWidget::onNetworkError(const QString& err) {
    statusLabel_->setText(QStringLiteral("\u7f51\u7edc\u9519\u8bef: ") + err);
    statusLabel_->setStyleSheet("font-size: 13px; color: #FF3B30;");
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
    statusLabel_->setStyleSheet("font-size: 13px; color: #FF9F0A;");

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
            statusLabel_->setStyleSheet("font-size: 13px; color: #FF3B30;");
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
    statusLabel_->setStyleSheet("font-size: 13px; color: #8E8E93;");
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
