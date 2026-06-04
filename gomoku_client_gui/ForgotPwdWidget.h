#ifndef FORGOTPWDWIDGET_H
#define FORGOTPWDWIDGET_H

#include <QWidget>
#include <QLineEdit>
#include <QPushButton>
#include <QLabel>
#include <QPoint>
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
    void applyQSS();
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void jellyPress(QPushButton* btn);
    void jellyRelease(QPushButton* btn);

    NetworkManager* network_;
    QPushButton* closeBtn_;
    QPushButton* minBtn_;
    QLineEdit* emailEdit_;
    QLineEdit* newPassEdit_;
    QLineEdit* confirmEdit_;
    QLineEdit* captchaEdit_;
    QPushButton* captchaBtn_;
    QPushButton* submitBtn_;
    QLabel* statusLabel_;
    bool submitting_ = false;
    QString captchaCode_;
    QPoint dragPosition_;
    QPushButton* jellyTarget_ = nullptr;
    QSize jellyBaseSize_;
};

#endif
