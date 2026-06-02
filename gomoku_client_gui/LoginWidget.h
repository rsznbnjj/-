#ifndef LOGINWIDGET_H
#define LOGINWIDGET_H

#include <QWidget>
#include <QLineEdit>
#include <QPushButton>
#include <QLabel>
#include <QPoint>
#include <QTimer>
#include <QVector>
#include "network/NetworkManager.h"

struct Particle {
    float x, y, speedY, speedX, size, opacity;
};

struct Ripple {
    float cx, cy, radius, maxRadius, opacity;
};

class LoginWidget : public QWidget {
    Q_OBJECT
    Q_PROPERTY(QColor rippleColor READ rippleColor WRITE setRippleColor)

public:
    explicit LoginWidget(QWidget* parent = nullptr);
    ~LoginWidget() override;

    static LoginWidget* instance() { return s_instance; }
    static QString loggedUsername() { return s_username; }
    NetworkManager* network() const { return network_; }
    void resetForReconnect();

    QColor rippleColor() const { return rippleColor_; }
    void setRippleColor(const QColor& c) { rippleColor_ = c; update(); }

signals:
    void loginSuccess();

private slots:
    void onLoginClicked();
    void onRegisterClicked();
    void onForgotPwd();
    void onConnected();
    void onHandshakeDone();
    void onDisconnected();
    void onNetworkError(const QString& err);
    void onAnimTick();
    void onLoginBtnPressed();
    void onLoginBtnReleased();

private:
    void setupUi();
    void applyQSS();
    void setInputsEnabled(bool enabled);

    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void initParticles();
    void drawBackground(QPainter& p);
    void drawParticles(QPainter& p);
    void drawRipple(QPainter& p);

    // Button ripple
    void startRipple(const QPoint& localPos);
    void advanceRipple();
    QPushButton* targetButtonAt(const QPoint& pos);

    static LoginWidget* s_instance;
    static QString s_username;

    NetworkManager* network_;
    QPushButton* closeBtn_;
    QPushButton* minBtn_;

    QLabel* titleLabel_;
    QLabel* statusLabel_;
    QLineEdit* userEdit_;
    QLineEdit* passEdit_;
    QLineEdit* captchaEdit_;
    QPushButton* captchaBtn_;
    QPushButton* loginBtn_;
    QPushButton* registerBtn_;
    QPushButton* forgotBtn_;

    bool connected_ = false;
    bool loginInProgress_ = false;
    QString captchaCode_;
    QPoint dragPosition_;

    // ── Animation ──
    QTimer* animTimer_;
    float bgPhase_ = 0.f;
    QVector<Particle> particles_;
    float gradientShift_ = 0.f;

    // Ripple
    QTimer* rippleTimer_;
    Ripple ripple_;
    bool rippleActive_ = false;
    QColor rippleColor_;
    bool loginBtnPressed_ = false;
};

#endif
