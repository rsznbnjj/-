#ifndef LOGINWIDGET_H
#define LOGINWIDGET_H

#include <QWidget>
#include <QLineEdit>
#include <QPushButton>
#include <QLabel>
#include <QPoint>
#include <QTimer>
#include "network/NetworkManager.h"

class LoginWidget : public QWidget {
    Q_OBJECT

public:
    explicit LoginWidget(QWidget* parent = nullptr);
    ~LoginWidget() override;

    static LoginWidget* instance() { return s_instance; }
    static QString loggedUsername() { return s_username; }
    NetworkManager* network() const { return network_; }
    void resetForReconnect();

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

private:
    void setupUi();
    void applyQSS();
    void setInputsEnabled(bool enabled);

    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;

    // Jelly button animation
    void jellyPress(QPushButton* btn);
    void jellyRelease(QPushButton* btn);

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

    // Jelly animation state
    QPushButton* jellyTarget_ = nullptr;
    QSize jellyBaseSize_;
};

#endif
