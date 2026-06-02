#ifndef REGISTERWIDGET_H
#define REGISTERWIDGET_H

#include <QWidget>
#include <QLineEdit>
#include <QPushButton>
#include <QLabel>
#include "network/NetworkManager.h"

class RegisterWidget : public QWidget {
    Q_OBJECT
public:
    explicit RegisterWidget(NetworkManager* network, QWidget* parent = nullptr);

signals:
    void registerSuccess(const QString& username);

private slots:
    void onSubmit();
    void onGetCode();
    void onReset();
    void onCaptchaResponse(quint16 cmdId, const QByteArray& body);

private:
    void setupUi();
    NetworkManager* network_;
    QLineEdit* userEdit_;
    QLineEdit* emailEdit_;
    QLineEdit* passEdit_;
    QLineEdit* confirmEdit_;
    QLineEdit* captchaEdit_;
    QPushButton* captchaBtn_;
    QPushButton* submitBtn_;
    QPushButton* resetBtn_;
    QLabel* statusLabel_;
    bool submitting_ = false;
    QString captchaCode_;
};

#endif
