#include "ChangePasswordDialog.h"
#include "network/NetworkManager.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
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
    setWindowFlags(Qt::FramelessWindowHint | Qt::Dialog);
    setAttribute(Qt::WA_TranslucentBackground);
    setFixedSize(420, 380);

    setupUi();
    applyQSS();

    connect(network_, &NetworkManager::packetReceived, this,
            [this](quint16 cmdId, const QByteArray& body) {
        if (cmdId != 1004) return;
        QJsonDocument doc = QJsonDocument::fromJson(body);
        QJsonObject resp = doc.object();
        int code = resp["code"].toInt(-1);

        if (code == 0) {
            statusLabel_->setText(QStringLiteral("\u5bc6\u7801\u4fee\u6539\u6210\u529f\uff01"));
            statusLabel_->setStyleSheet("color: #34C759; font-size: 14px; font-weight: bold;");
            QTimer::singleShot(800, this, [this]() {
                QMessageBox::information(this, QStringLiteral("\u6210\u529f"), QStringLiteral("\u5bc6\u7801\u4fee\u6539\u6210\u529f\uff01"));
                accept();
            });
        } else {
            statusLabel_->setText(resp["message"].toString());
            statusLabel_->setStyleSheet("color: #FF3B30; font-size: 13px;");
            submitBtn_->setEnabled(true);
        }
    });
}

// ============================================================================
// Paint — Mac frosted glass
// ============================================================================

void ChangePasswordDialog::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    int w = width();
    int h = height();

    QLinearGradient desktopBg(0, 0, w, h);
    desktopBg.setColorAt(0.0, QColor("#e8edf2"));
    desktopBg.setColorAt(0.35, QColor("#dee4ec"));
    desktopBg.setColorAt(0.65, QColor("#d8e0e8"));
    desktopBg.setColorAt(1.0, QColor("#d2dce6"));
    p.fillRect(rect(), desktopBg);

    const int margin = 16;
    QRectF glassRect(margin, margin, w - 2 * margin, h - 2 * margin);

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

    QLinearGradient highlight(glassRect.topLeft(), glassRect.topLeft() + QPointF(0, glassRect.height() * 0.4));
    highlight.setColorAt(0.0, QColor(255, 255, 255, 40));
    highlight.setColorAt(1.0, QColor(255, 255, 255, 0));
    p.fillPath(glassPath, highlight);
}

// ============================================================================
// UI
// ============================================================================

void ChangePasswordDialog::setupUi() {
    QWidget* mainContainer = new QWidget(this);
    mainContainer->setObjectName("mainContainer");
    mainContainer->setGeometry(16, 16, 388, 348);

    auto* titleBar = new QHBoxLayout();
    titleBar->setContentsMargins(0, 18, 20, 0);
    titleBar->addStretch();

    closeBtn_ = new QPushButton(mainContainer);
    closeBtn_->setObjectName("BtnClose");
    closeBtn_->setToolTip(QStringLiteral("\u5173\u95ed"));
    connect(closeBtn_, &QPushButton::clicked, this, &QDialog::reject);
    titleBar->addWidget(closeBtn_);

    auto* title = new QLabel(QStringLiteral("\u4fee\u6539\u5bc6\u7801"), mainContainer);
    title->setObjectName("TitleLabel");
    title->setAlignment(Qt::AlignCenter);

    auto* form = new QFormLayout();
    form->setSpacing(10);

    oldPassEdit_ = new QLineEdit();
    oldPassEdit_->setObjectName("InputField");
    oldPassEdit_->setEchoMode(QLineEdit::Password);
    oldPassEdit_->setPlaceholderText(QStringLiteral("\u8bf7\u8f93\u5165\u5f53\u524d\u5bc6\u7801"));
    form->addRow(QStringLiteral("\u5f53\u524d\u5bc6\u7801:"), oldPassEdit_);

    newPassEdit_ = new QLineEdit();
    newPassEdit_->setObjectName("InputField");
    newPassEdit_->setEchoMode(QLineEdit::Password);
    newPassEdit_->setPlaceholderText("8-32\u4f4d\uff0c\u81f3\u5c111\u5b57\u6bcd+1\u6570\u5b57");
    form->addRow(QStringLiteral("\u65b0\u5bc6\u7801:"), newPassEdit_);

    confirmEdit_ = new QLineEdit();
    confirmEdit_->setObjectName("InputField");
    confirmEdit_->setEchoMode(QLineEdit::Password);
    confirmEdit_->setPlaceholderText(QStringLiteral("\u8bf7\u518d\u6b21\u8f93\u5165\u65b0\u5bc6\u7801"));
    form->addRow(QStringLiteral("\u786e\u8ba4\u65b0\u5bc6\u7801:"), confirmEdit_);

    statusLabel_ = new QLabel("", mainContainer);
    statusLabel_->setObjectName("StatusText");
    statusLabel_->setAlignment(Qt::AlignCenter);

    submitBtn_ = new QPushButton(QStringLiteral("\u786e\u8ba4\u4fee\u6539"), mainContainer);
    submitBtn_->setObjectName("PrimaryButton");
    submitBtn_->setCursor(Qt::PointingHandCursor);
    connect(submitBtn_, &QPushButton::pressed, this, [this]() { jellyPress(submitBtn_); });
    connect(submitBtn_, &QPushButton::released, this, [this]() { jellyRelease(submitBtn_); });
    connect(submitBtn_, &QPushButton::clicked, this, &ChangePasswordDialog::onSubmit);

    auto* content = new QVBoxLayout();
    content->setContentsMargins(32, 8, 32, 28);
    content->setSpacing(14);
    content->addWidget(title);
    content->addSpacing(6);
    content->addLayout(form);
    content->addWidget(statusLabel_);
    content->addSpacing(4);
    content->addWidget(submitBtn_);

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

void ChangePasswordDialog::applyQSS() {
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

        QLabel#TitleLabel {
            font-size: 24px; font-weight: 500; color: #1D1D1F; padding: 4px 0;
        }

        QLabel#StatusText {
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
    )");
}

// ============================================================================
// Jelly animation
// ============================================================================

void ChangePasswordDialog::jellyPress(QPushButton* btn) {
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

void ChangePasswordDialog::jellyRelease(QPushButton* btn) {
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

void ChangePasswordDialog::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        dragPosition_ = event->globalPos() - frameGeometry().topLeft();
        event->accept();
    }
    QDialog::mousePressEvent(event);
}

void ChangePasswordDialog::mouseMoveEvent(QMouseEvent* event) {
    if (event->buttons() & Qt::LeftButton) {
        move(event->globalPos() - dragPosition_);
        event->accept();
    }
}

// ============================================================================
// Submit
// ============================================================================

void ChangePasswordDialog::onSubmit() {
    QString oldPass = oldPassEdit_->text();
    QString newPass = newPassEdit_->text();
    QString confirm = confirmEdit_->text();

    if (oldPass.isEmpty()) {
        statusLabel_->setText(QStringLiteral("\u8bf7\u8f93\u5165\u5f53\u524d\u5bc6\u7801"));
        statusLabel_->setStyleSheet("color: #FF3B30; font-size: 13px;"); return;
    }
    if (newPass.length() < 8 || newPass.length() > 32) {
        statusLabel_->setText(QStringLiteral("\u65b0\u5bc6\u7801\u9700\u89818-32\u4f4d"));
        statusLabel_->setStyleSheet("color: #FF3B30; font-size: 13px;"); return;
    }
    QRegularExpression lr("[a-zA-Z]"), dr("[0-9]");
    if (!lr.match(newPass).hasMatch() || !dr.match(newPass).hasMatch()) {
        statusLabel_->setText(QStringLiteral("\u65b0\u5bc6\u7801\u81f3\u5c111\u5b57\u6bcd+1\u6570\u5b57"));
        statusLabel_->setStyleSheet("color: #FF3B30; font-size: 13px;"); return;
    }
    if (newPass != confirm) {
        statusLabel_->setText(QStringLiteral("\u4e24\u6b21\u5bc6\u7801\u4e0d\u4e00\u81f4"));
        statusLabel_->setStyleSheet("color: #FF3B30; font-size: 13px;"); return;
    }

    submitBtn_->setEnabled(false);
    submitBtn_->setText(QStringLiteral("\u4fee\u6539\u4e2d..."));
    statusLabel_->setText(QStringLiteral("\u6b63\u5728\u4fee\u6539..."));
    statusLabel_->setStyleSheet("color: #FF9F0A; font-size: 13px;");

    QJsonObject req;
    req["sessionId"] = sessionId_;
    req["oldPassword"] = oldPass;
    req["newPassword"] = newPass;
    QJsonDocument doc(req);
    QByteArray json = doc.toJson(QJsonDocument::Compact);
    std::vector<uint8_t> body(json.begin(), json.end());
    network_->sendPacket(1004, body);
}
