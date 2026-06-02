#ifndef FORGOTPWDWIDGET_H
#define FORGOTPWDWIDGET_H

#include <QWidget>
#include <QLineEdit>
#include <QPushButton>
#include <QLabel>
#include "network/NetworkManager.h"

class ForgotPwdWidget : public QWidget {
    Q_OBJECT
public:
    explicit ForgotPwdWidget(NetworkManager* network, QWidget* parent = nullptr);

private slots:
    void onGetCode();
    void onSubmit();
    void onCaptchaResponse(quint16 cmdId, const QByteArray& body);

private:
    void setupUi();
    NetworkManager* network_;
    QLineEdit* emailEdit_;
    QLineEdit* newPassEdit_;
    QLineEdit* confirmEdit_;
    QLineEdit* captchaEdit_;
    QPushButton* captchaBtn_;
    QPushButton* submitBtn_;
    QLabel* statusLabel_;
    bool submitting_ = false;
    QString captchaCode_;
};

#endif
