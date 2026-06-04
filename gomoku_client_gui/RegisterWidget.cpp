#include "RegisterWidget.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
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
    setWindowFlags(Qt::FramelessWindowHint | Qt::Window);
    setAttribute(Qt::WA_TranslucentBackground);
    setFixedSize(480, 580);

    setupUi();
    applyQSS();

    connect(network_, &NetworkManager::packetReceived,
            this, &RegisterWidget::onCaptchaResponse);
}

// ============================================================================
// Paint — Mac frosted glass
// ============================================================================

void RegisterWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    int w = width();
    int h = height();

    // ── Mac desktop gradient ──
    QLinearGradient desktopBg(0, 0, w, h);
    desktopBg.setColorAt(0.0, QColor("#e8edf2"));
    desktopBg.setColorAt(0.35, QColor("#dee4ec"));
    desktopBg.setColorAt(0.65, QColor("#d8e0e8"));
    desktopBg.setColorAt(1.0, QColor("#d2dce6"));
    QPainterPath bgPath;
    bgPath.addRoundedRect(QRectF(0, 0, w, h), 20, 20);
    p.fillPath(bgPath, desktopBg);

    // ── Frosted glass container ──
    const int margin = 16;
    QRectF glassRect(margin, margin, w - 2 * margin, h - 2 * margin);

    // Shadow
    for (int i = 3; i >= 0; --i) {
        QRectF shadowRect = glassRect.translated(0, 4 + i * 2);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(0, 0, 0, 6 + i * 5), 1));
        p.drawRoundedRect(shadowRect, 20, 20);
    }

    QPainterPath glassPath;
    glassPath.addRoundedRect(glassRect, 20, 20);
    p.fillPath(glassPath, QColor(255, 255, 255, 56));

    QPen glassBorder(QColor(255, 255, 255, 89), 1);
    p.setPen(glassBorder);
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(glassRect, 20, 20);

    // Top highlight
    QLinearGradient highlight(glassRect.topLeft(), glassRect.topLeft() + QPointF(0, glassRect.height() * 0.4));
    highlight.setColorAt(0.0, QColor(255, 255, 255, 40));
    highlight.setColorAt(1.0, QColor(255, 255, 255, 0));
    p.fillPath(glassPath, highlight);
}

// ============================================================================
// UI
// ============================================================================

void RegisterWidget::setupUi() {
    QWidget* mainContainer = new QWidget(this);
    mainContainer->setObjectName("mainContainer");
    mainContainer->setGeometry(16, 16, 448, 548);

    // ── Title bar (window controls) ──
    auto* titleBar = new QHBoxLayout();
    titleBar->setContentsMargins(0, 18, 20, 0);
    titleBar->setSpacing(10);
    titleBar->addStretch();

    minBtn_ = new QPushButton(mainContainer);
    minBtn_->setObjectName("BtnMin");
    minBtn_->setToolTip(QStringLiteral("\u6700\u5c0f\u5316"));
    connect(minBtn_, &QPushButton::clicked, this, &QWidget::showMinimized);
    titleBar->addWidget(minBtn_);

    closeBtn_ = new QPushButton(mainContainer);
    closeBtn_->setObjectName("BtnClose");
    closeBtn_->setToolTip(QStringLiteral("\u5173\u95ed"));
    connect(closeBtn_, &QPushButton::clicked, this, &QWidget::close);
    titleBar->addWidget(closeBtn_);

    // ── Title ──
    auto* title = new QLabel(QStringLiteral("\u6ce8\u518c\u65b0\u8d26\u53f7"), mainContainer);
    title->setObjectName("TitleLabel");
    title->setAlignment(Qt::AlignCenter);

    // ── Form ──
    auto* form = new QFormLayout();
    form->setSpacing(10);

    userEdit_ = new QLineEdit();
    userEdit_->setObjectName("InputField");
    userEdit_->setPlaceholderText("4-16\u4f4d\uff0c\u5b57\u6bcd\u5f00\u5934\uff0c\u53ef\u542b\u6570\u5b57\u4e0b\u5212\u7ebf");
    form->addRow(QStringLiteral("\u7528\u6237\u540d:"), userEdit_);

    emailEdit_ = new QLineEdit();
    emailEdit_->setObjectName("InputField");
    emailEdit_->setPlaceholderText(QStringLiteral("\u7528\u4e8e\u627e\u56de\u5bc6\u7801\uff0c\u5982 user@example.com"));
    form->addRow(QStringLiteral("\u90ae\u7bb1:"), emailEdit_);

    passEdit_ = new QLineEdit();
    passEdit_->setObjectName("InputField");
    passEdit_->setEchoMode(QLineEdit::Password);
    passEdit_->setPlaceholderText("8-32\u4f4d\uff0c\u81f3\u5c111\u4e2a\u5b57\u6bcd+1\u4e2a\u6570\u5b57");
    form->addRow(QStringLiteral("\u5bc6\u7801:"), passEdit_);

    confirmEdit_ = new QLineEdit();
    confirmEdit_->setObjectName("InputField");
    confirmEdit_->setEchoMode(QLineEdit::Password);
    confirmEdit_->setPlaceholderText(QStringLiteral("\u8bf7\u518d\u6b21\u8f93\u5165\u5bc6\u7801"));
    form->addRow(QStringLiteral("\u786e\u8ba4\u5bc6\u7801:"), confirmEdit_);

    // ── Captcha row ──
    captchaEdit_ = new QLineEdit();
    captchaEdit_->setObjectName("InputField");
    captchaEdit_->setPlaceholderText(QStringLiteral("\u9a8c\u8bc1\u7801"));

    captchaBtn_ = new QPushButton(QStringLiteral("\u83b7\u53d6\u9a8c\u8bc1\u7801"));
    captchaBtn_->setObjectName("CaptchaButton");
    captchaBtn_->setFixedWidth(130);
    captchaBtn_->setCursor(Qt::PointingHandCursor);
    connect(captchaBtn_, &QPushButton::clicked, this, &RegisterWidget::onGetCode);

    auto* capRow = new QHBoxLayout();
    capRow->setSpacing(10);
    capRow->addWidget(captchaEdit_);
    capRow->addWidget(captchaBtn_);

    // ── Status ──
    statusLabel_ = new QLabel("", mainContainer);
    statusLabel_->setObjectName("StatusLabel");
    statusLabel_->setAlignment(Qt::AlignCenter);

    // ── Buttons ──
    submitBtn_ = new QPushButton(QStringLiteral("\u63d0\u4ea4\u6ce8\u518c"), mainContainer);
    submitBtn_->setObjectName("PrimaryButton");
    submitBtn_->setCursor(Qt::PointingHandCursor);
    connect(submitBtn_, &QPushButton::pressed, this, [this]() { jellyPress(submitBtn_); });
    connect(submitBtn_, &QPushButton::released, this, [this]() { jellyRelease(submitBtn_); });
    connect(submitBtn_, &QPushButton::clicked, this, &RegisterWidget::onSubmit);

    resetBtn_ = new QPushButton(QStringLiteral("\u91cd\u7f6e"), mainContainer);
    resetBtn_->setObjectName("SecondaryButton");
    resetBtn_->setCursor(Qt::PointingHandCursor);
    connect(resetBtn_, &QPushButton::clicked, this, &RegisterWidget::onReset);

    // ── Layout ──
    auto* content = new QVBoxLayout();
    content->setContentsMargins(40, 8, 40, 32);
    content->setSpacing(14);
    content->addWidget(title);
    content->addSpacing(6);
    content->addLayout(form);
    content->addLayout(capRow);
    content->addWidget(statusLabel_);
    content->addSpacing(4);
    content->addWidget(submitBtn_);
    content->addWidget(resetBtn_);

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
// QSS
// ============================================================================

void RegisterWidget::applyQSS() {
    setStyleSheet(R"(
        * { font-family: -apple-system, "Segoe UI", "Microsoft YaHei", sans-serif; }
        QWidget#mainContainer { background-color: transparent; }

        QPushButton#BtnClose {
            border-radius: 11px; min-width: 22px; max-width: 22px;
            min-height: 22px; max-height: 22px;
            border: 1px solid rgba(0,0,0,0.06);
            background-color: #FF5F56;
        }
        QPushButton#BtnClose:hover { background-color: #FF3B30; }

        QPushButton#BtnMin {
            border-radius: 11px; min-width: 22px; max-width: 22px;
            min-height: 22px; max-height: 22px;
            border: 1px solid rgba(0,0,0,0.06);
            background-color: #007AFF;
        }
        QPushButton#BtnMin:hover { background-color: #0062CC; }

        QLabel#TitleLabel {
            font-size: 28px; font-weight: 500; color: #1D1D1F; padding: 4px 0;
        }

        QLabel#StatusLabel {
            font-size: 13px; color: #8E8E93;
        }

        QLineEdit#InputField {
            background: rgba(255,255,255,0.35);
            border: 1px solid rgba(0,0,0,0.12); border-radius: 10px;
            padding: 0 16px; font-size: 16px; color: #1D1D1F;
            min-height: 44px; max-height: 44px;
            selection-background-color: #007AFF;
        }
        QLineEdit#InputField:focus {
            border: 2px solid #007AFF; padding: 0 15px;
            background: rgba(255,255,255,0.45);
        }

        QPushButton#PrimaryButton {
            background-color: #007AFF; color: #FFFFFF; border: none;
            border-radius: 12px; font-size: 18px; font-weight: 500;
            min-height: 50px; max-height: 50px;
        }
        QPushButton#PrimaryButton:hover { background-color: #0062CC; }
        QPushButton#PrimaryButton:pressed { background-color: #0052AA; }
        QPushButton#PrimaryButton:disabled { background-color: rgba(176,212,255,0.6); }

        QPushButton#SecondaryButton {
            background: rgba(255,255,255,0.38); color: #1D1D1F;
            border: 1px solid rgba(0,0,0,0.10); border-radius: 10px;
            font-size: 14px; min-height: 40px; max-height: 40px;
        }
        QPushButton#SecondaryButton:hover { background: rgba(255,255,255,0.55); }

        QPushButton#CaptchaButton {
            background: rgba(255,255,255,0.38); color: #1D1D1F;
            border: 1px solid rgba(0,0,0,0.10); border-radius: 10px;
            font-size: 13px; min-height: 44px; max-height: 44px;
        }
        QPushButton#CaptchaButton:hover { background: rgba(255,255,255,0.55); }
        QPushButton#CaptchaButton:disabled {
            color: #C7C7CC; border-color: rgba(0,0,0,0.05);
            background: rgba(248,248,250,0.5);
        }
    )");
}

// ============================================================================
// Jelly animation
// ============================================================================

void RegisterWidget::jellyPress(QPushButton* btn) {
    if (!btn || jellyTarget_) return;
    jellyTarget_ = btn;
    jellyBaseSize_ = btn->size();

    QPropertyAnimation* anim = new QPropertyAnimation(btn, "geometry", this);
    QRect geo = btn->geometry();
    QRect shrunk(geo.x() + 2, geo.y() + 2, geo.width() - 4, geo.height() - 4);
    anim->setDuration(80);
    anim->setStartValue(geo);
    anim->setEndValue(shrunk);
    anim->setEasingCurve(QEasingCurve::InOutQuad);
    anim->start(QAbstractAnimation::DeleteWhenStopped);
}

void RegisterWidget::jellyRelease(QPushButton* btn) {
    if (!btn || btn != jellyTarget_) return;
    jellyTarget_ = nullptr;

    QPropertyAnimation* anim = new QPropertyAnimation(btn, "geometry", this);
    QRect geo = btn->geometry();
    QRect restored(geo.x() - 2, geo.y() - 2, jellyBaseSize_.width(), jellyBaseSize_.height());
    anim->setDuration(280);
    anim->setStartValue(geo);
    anim->setEndValue(restored);
    anim->setEasingCurve(QEasingCurve::OutBack);
    anim->start(QAbstractAnimation::DeleteWhenStopped);
}

// ============================================================================
// Window dragging
// ============================================================================

void RegisterWidget::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        dragPosition_ = event->globalPos() - frameGeometry().topLeft();
        event->accept();
    }
    QWidget::mousePressEvent(event);
}

void RegisterWidget::mouseMoveEvent(QMouseEvent* event) {
    if (event->buttons() & Qt::LeftButton) {
        move(event->globalPos() - dragPosition_);
        event->accept();
    }
}

// ============================================================================
// Captcha
// ============================================================================

void RegisterWidget::onGetCode() {
    if (submitting_) return;
    QString e = emailEdit_->text().trimmed();
    if (e.isEmpty()) { QMessageBox::warning(this, QStringLiteral("\u63d0\u793a"), QStringLiteral("\u8bf7\u5148\u8f93\u5165\u90ae\u7bb1")); return; }
    if (!e.contains('@') || !e.contains('.')) { QMessageBox::warning(this, QStringLiteral("\u63d0\u793a"), QStringLiteral("\u90ae\u7bb1\u683c\u5f0f\u4e0d\u6b63\u786e")); return; }
    captchaCode_.clear();
    captchaBtn_->setEnabled(false);
    captchaBtn_->setText(QStringLiteral("\u53d1\u9001\u4e2d..."));
    QJsonObject r; r["email"] = e;
    QByteArray j = QJsonDocument(r).toJson(QJsonDocument::Compact);
    network_->sendPacket(1006, std::vector<uint8_t>(j.begin(), j.end()));
}

void RegisterWidget::onCaptchaResponse(quint16 cmdId, const QByteArray& body) {
    if (cmdId != 1006) return;
    auto r = QJsonDocument::fromJson(body).object();
    if (r["code"].toInt() == 0) {
        captchaCode_ = r["verifyCode"].toString();
        captchaBtn_->setText(QStringLiteral("\u5df2\u53d1\u9001"));
        captchaBtn_->setEnabled(false);
        captchaBtn_->setStyleSheet(
            "#CaptchaButton{color:#34C759;border-color:#34C759;background:rgba(52,199,89,0.08);"
            "font-weight:bold;border-radius:10px;height:44px;font-size:13px;}");
        statusLabel_->setText(QStringLiteral("\u9a8c\u8bc1\u7801\u5df2\u53d1\u9001\uff0c5\u5206\u949f\u5185\u6709\u6548"));
        statusLabel_->setStyleSheet("font-size:13px;color:#34C759;");
        auto* toast = new QLabel(QString(QStringLiteral("\u9a8c\u8bc1\u7801: %1")).arg(captchaCode_), this);
        toast->setAlignment(Qt::AlignCenter);
        toast->setStyleSheet(
            "QLabel{background:#007AFF;color:white;font-size:24px;font-weight:bold;"
            "padding:12px 24px;border-radius:8px;}");
        toast->adjustSize();
        toast->move((width() - toast->width()) / 2, 20);
        toast->show();
        QTimer::singleShot(5000, toast, &QLabel::deleteLater);
    } else {
        captchaBtn_->setEnabled(true);
        captchaBtn_->setText(QStringLiteral("\u83b7\u53d6\u9a8c\u8bc1\u7801"));
        QMessageBox::warning(this, QStringLiteral("\u63d0\u793a"), r["message"].toString());
    }
}

// ============================================================================
// Submit
// ============================================================================

void RegisterWidget::onSubmit() {
    if (submitting_) return;
    QString user = userEdit_->text().trimmed();
    QString pass = passEdit_->text();
    QString confirm = confirmEdit_->text();
    QString code = captchaEdit_->text().trimmed();

    if (user.length() < 4 || user.length() > 16) {
        QMessageBox::warning(this, QStringLiteral("\u8f93\u5165\u63d0\u793a"), QStringLiteral("\u7528\u6237\u540d\u9700\u89814-16\u4f4d")); return;
    }
    QRegularExpression userRe("^[a-zA-Z][a-zA-Z0-9_]*$");
    if (!userRe.match(user).hasMatch()) {
        QMessageBox::warning(this, QStringLiteral("\u8f93\u5165\u63d0\u793a"), QStringLiteral("\u7528\u6237\u540d\u5fc5\u987b\u4ee5\u5b57\u6bcd\u5f00\u5934\uff0c\u53ea\u5141\u8bb8\u5b57\u6bcd\u3001\u6570\u5b57\u3001\u4e0b\u5212\u7ebf")); return;
    }
    if (pass.length() < 8 || pass.length() > 32) {
        QMessageBox::warning(this, QStringLiteral("\u8f93\u5165\u63d0\u793a"), QStringLiteral("\u5bc6\u7801\u9700\u89818-32\u4f4d")); return;
    }
    QRegularExpression lr("[a-zA-Z]"), dr("[0-9]");
    if (!lr.match(pass).hasMatch() || !dr.match(pass).hasMatch()) {
        QMessageBox::warning(this, QStringLiteral("\u8f93\u5165\u63d0\u793a"), QStringLiteral("\u5bc6\u7801\u5fc5\u987b\u5305\u542b\u81f3\u5c111\u4e2a\u5b57\u6bcd\u548c1\u4e2a\u6570\u5b57")); return;
    }
    if (pass != confirm) {
        QMessageBox::warning(this, QStringLiteral("\u63d0\u793a"), QStringLiteral("\u4e24\u6b21\u8f93\u5165\u7684\u5bc6\u7801\u4e0d\u4e00\u81f4")); return;
    }
    if (captchaCode_.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("\u63d0\u793a"), QStringLiteral("\u8bf7\u5148\u83b7\u53d6\u9a8c\u8bc1\u7801")); return;
    }
    if (code != captchaCode_) {
        QMessageBox::warning(this, QStringLiteral("\u63d0\u793a"), QStringLiteral("\u9a8c\u8bc1\u7801\u9519\u8bef\uff0c\u8bf7\u91cd\u65b0\u83b7\u53d6")); return;
    }

    QString email = emailEdit_->text().trimmed();
    if (email.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("\u63d0\u793a"), QStringLiteral("\u8bf7\u8f93\u5165\u90ae\u7bb1")); return;
    }

    submitting_ = true;
    submitBtn_->setEnabled(false);
    submitBtn_->setText(QStringLiteral("\u63d0\u4ea4\u4e2d..."));
    statusLabel_->setText(QStringLiteral("\u6b63\u5728\u6ce8\u518c..."));
    statusLabel_->setStyleSheet("font-size:13px;color:#FF9F0A;");

    QJsonObject req;
    req["username"] = user; req["password"] = pass;
    req["email"] = email; req["code"] = code;
    QByteArray j = QJsonDocument(req).toJson(QJsonDocument::Compact);
    network_->sendPacket(1001, std::vector<uint8_t>(j.begin(), j.end()));

    auto* conn = new QMetaObject::Connection();
    *conn = connect(network_, &NetworkManager::packetReceived, this,
        [this, conn](quint16 cmdId, const QByteArray& body) {
        if (cmdId != 1001) return;
        disconnect(*conn); delete conn;
        auto r = QJsonDocument::fromJson(body).object();
        int code = r["code"].toInt(-1);
        submitting_ = false;
        submitBtn_->setEnabled(true);
        submitBtn_->setText(QStringLiteral("\u63d0\u4ea4\u6ce8\u518c"));
        statusLabel_->setText("");

        if (code == 0) {
            QMessageBox::information(this, QStringLiteral("\u606d\u559c"), QStringLiteral("\u6ce8\u518c\u6210\u529f\uff01\n\u8bf7\u8fd4\u56de\u767b\u5f55\u754c\u9762\u767b\u5f55\u3002"));
            emit registerSuccess(r["username"].toString());
            close();
        } else {
            QMessageBox::warning(this, QStringLiteral("\u6ce8\u518c\u5931\u8d25"), r["message"].toString());
        }
    });
}

void RegisterWidget::onReset() {
    userEdit_->clear(); emailEdit_->clear(); passEdit_->clear(); confirmEdit_->clear(); captchaEdit_->clear();
    captchaCode_.clear();
    captchaBtn_->setEnabled(true); captchaBtn_->setText(QStringLiteral("\u83b7\u53d6\u9a8c\u8bc1\u7801"));
    captchaBtn_->setStyleSheet("");
    statusLabel_->clear();
}
