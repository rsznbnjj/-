#ifndef CREATEROOMDIALOG_H
#define CREATEROOMDIALOG_H

#include <QDialog>
#include <QLineEdit>
#include <QPushButton>
#include <QLabel>
#include <QComboBox>
#include <QPoint>
#include <QSize>

class NetworkManager;

class CreateRoomDialog : public QDialog {
    Q_OBJECT
public:
    explicit CreateRoomDialog(NetworkManager* network, const QString& sessionId,
                               QWidget* parent = nullptr);
    uint64_t createdRoomId() const { return createdRoomId_; }

private slots:
    void onSubmit();
    void onResponse(quint16 cmdId, const QByteArray& body);

private:
    void setupUi();
    void applyQSS();
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;

    NetworkManager* network_;
    QString sessionId_;
    uint64_t createdRoomId_ = 0;
    QPushButton* closeBtn_;
    QLineEdit* nameEdit_;
    QLineEdit* passEdit_;
    QComboBox* playersCombo_;
    QComboBox* boardCombo_;
    QPushButton* submitBtn_;
    QLabel* statusLabel_;
    bool submitting_ = false;
    QPoint dragPosition_;
    QMetaObject::Connection responseConn_;
};

#endif
