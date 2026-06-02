#ifndef CHANGEPASSWORDDIALOG_H
#define CHANGEPASSWORDDIALOG_H

#include <QDialog>
#include <QLineEdit>
#include <QPushButton>
#include <QLabel>

class NetworkManager;

// 修改密码对话框 — 登录状态下使用，无需验证码
class ChangePasswordDialog : public QDialog {
    Q_OBJECT

public:
    explicit ChangePasswordDialog(NetworkManager* network,
                                   const QString& sessionId,
                                   QWidget* parent = nullptr);

private slots:
    void onSubmit();

private:
    void setupUi();

    NetworkManager* network_;
    QString sessionId_;
    QLineEdit* oldPassEdit_;
    QLineEdit* newPassEdit_;
    QLineEdit* confirmEdit_;
    QPushButton* submitBtn_;
    QLabel* statusLabel_;
};

#endif
