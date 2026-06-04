#ifndef CHANGEPASSWORDDIALOG_H
#define CHANGEPASSWORDDIALOG_H

#include <QDialog>
#include <QLineEdit>
#include <QPushButton>
#include <QLabel>
#include <QPoint>

class NetworkManager;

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
    void applyQSS();
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void jellyPress(QPushButton* btn);
    void jellyRelease(QPushButton* btn);

    NetworkManager* network_;
    QString sessionId_;
    QPushButton* closeBtn_;
    QLineEdit* oldPassEdit_;
    QLineEdit* newPassEdit_;
    QLineEdit* confirmEdit_;
    QPushButton* submitBtn_;
    QLabel* statusLabel_;
    QPoint dragPosition_;
    QPushButton* jellyTarget_ = nullptr;
    QSize jellyBaseSize_;
};

#endif
