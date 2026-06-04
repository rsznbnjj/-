#ifndef GAMEMAINWINDOW_H
#define GAMEMAINWINDOW_H

#include <QMainWindow>
#include <QLabel>
#include <QTextEdit>
#include <QPushButton>
#include <QPoint>
#include <QSizeGrip>

class NetworkManager;

class GameMainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit GameMainWindow(NetworkManager* network, QWidget* parent = nullptr);
    void setCurrentUser(const QString& username, const QString& userInfo,
                        const QString& sessionId);
signals:
    void logoutRequested();

private slots:
    void onChangePassword();

private:
    void setupUi();
    void applyQSS();
    void paintEvent(QPaintEvent* event) override;
    bool nativeEvent(const QByteArray& eventType, void* message, long* result) override;

    NetworkManager* network_;
    QString sessionId_;
    QLabel* welcomeLabel_;
    QLabel* userDetailLabel_;
    QTextEdit* logView_;
    QPushButton* logoutBtn_;
    QPushButton* changePwdBtn_;
    QPushButton* closeBtn_;
    QPushButton* minBtn_;
    QPushButton* maxBtn_;
    QPoint dragPosition_;
    bool dragging_ = false;
};

#endif
