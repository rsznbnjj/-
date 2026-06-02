#include "ChangePasswordDialog.h"
#include "network/NetworkManager.h"
#include <QVBoxLayout>
#include <QFormLayout>
#include <QMessageBox>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QTimer>

ChangePasswordDialog::ChangePasswordDialog(NetworkManager* network,
                                             const QString& sessionId,
                                             QWidget* parent)
    : QDialog(parent), network_(network), sessionId_(sessionId)
{
    setupUi();
    setWindowTitle("修改密码");
    setFixedSize(350, 250);

    connect(network_, &NetworkManager::packetReceived, this,
            [this](quint16 cmdId, const QByteArray& body) {
        if (cmdId != 1004) return;
        QJsonDocument doc = QJsonDocument::fromJson(body);
        QJsonObject resp = doc.object();
        int code = resp["code"].toInt(-1);

        if (code == 0) {
            statusLabel_->setText("密码修改成功！");
            statusLabel_->setStyleSheet("color: green; font-weight: bold;");
            QTimer::singleShot(800, this, [this]() {
                QMessageBox::information(this, "成功", "密码修改成功！");
                accept();
            });
        } else {
            statusLabel_->setText(resp["message"].toString());
            statusLabel_->setStyleSheet("color: red;");
            submitBtn_->setEnabled(true);
        }
    });
}

void ChangePasswordDialog::setupUi() {
    QVBoxLayout* main = new QVBoxLayout(this);

    QFormLayout* form = new QFormLayout();
    oldPassEdit_ = new QLineEdit();
    oldPassEdit_->setEchoMode(QLineEdit::Password);
    oldPassEdit_->setPlaceholderText("请输入当前密码");
    form->addRow("当前密码:", oldPassEdit_);

    newPassEdit_ = new QLineEdit();
    newPassEdit_->setEchoMode(QLineEdit::Password);
    newPassEdit_->setPlaceholderText("8-32位，至少1字母+1数字");
    form->addRow("新密码:", newPassEdit_);

    confirmEdit_ = new QLineEdit();
    confirmEdit_->setEchoMode(QLineEdit::Password);
    confirmEdit_->setPlaceholderText("请再次输入新密码");
    form->addRow("确认新密码:", confirmEdit_);

    main->addLayout(form);

    statusLabel_ = new QLabel("");
    statusLabel_->setAlignment(Qt::AlignCenter);
    main->addWidget(statusLabel_);

    submitBtn_ = new QPushButton("确认修改");
    submitBtn_->setMinimumHeight(36);
    submitBtn_->setStyleSheet(
        "QPushButton { background: #1890FF; color: white; border-radius: 4px; font-size: 14px; }"
        "QPushButton:hover { background: #40A9FF; }"
        "QPushButton:disabled { background: #ccc; }");
    main->addWidget(submitBtn_);

    connect(submitBtn_, &QPushButton::clicked, this, &ChangePasswordDialog::onSubmit);
}

void ChangePasswordDialog::onSubmit() {
    QString oldPass = oldPassEdit_->text();
    QString newPass = newPassEdit_->text();
    QString confirm = confirmEdit_->text();

    if (oldPass.isEmpty()) {
        statusLabel_->setText("请输入当前密码"); statusLabel_->setStyleSheet("color: red;"); return;
    }
    if (newPass.length() < 8 || newPass.length() > 32) {
        statusLabel_->setText("新密码需要8-32位"); statusLabel_->setStyleSheet("color: red;"); return;
    }
    QRegularExpression lr("[a-zA-Z]"), dr("[0-9]");
    if (!lr.match(newPass).hasMatch() || !dr.match(newPass).hasMatch()) {
        statusLabel_->setText("新密码至少1字母+1数字"); statusLabel_->setStyleSheet("color: red;"); return;
    }
    if (newPass != confirm) {
        statusLabel_->setText("两次密码不一致"); statusLabel_->setStyleSheet("color: red;"); return;
    }

    submitBtn_->setEnabled(false);
    submitBtn_->setText("修改中...");
    statusLabel_->setText("正在修改...");
    statusLabel_->setStyleSheet("color: orange;");

    QJsonObject req;
    req["sessionId"] = sessionId_;
    req["oldPassword"] = oldPass;
    req["newPassword"] = newPass;
    QJsonDocument doc(req);
    QByteArray json = doc.toJson(QJsonDocument::Compact);
    std::vector<uint8_t> body(json.begin(), json.end());
    network_->sendPacket(1004, body);
}
