#ifndef LOBBYWIDGET_H
#define LOBBYWIDGET_H

#include <QWidget>
#include <QLabel>
#include <QTableWidget>
#include <QPushButton>
#include <QTextEdit>
#include <QLineEdit>
#include <QTimer>
#include <QListView>
#include <QStandardItemModel>
#include <QJsonObject>

class NetworkManager;

class LobbyWidget : public QWidget
{
    Q_OBJECT

public:
    explicit LobbyWidget(NetworkManager* network, QWidget* parent = nullptr);
    ~LobbyWidget() = default;

    void setSessionInfo(const QString& sessionId, const QJsonObject& userInfo);
    void updateOnlineCount(int count);
    void appendChatMessage(const QString& username, const QString& message);
    void refreshRoomList();

signals:
    void createRoomRequested();
    void joinRoomRequested(uint64_t roomId);
    void logoutRequested();

private slots:
    void onRefreshRooms();
    void onSendChat();
    void onChangePassword();
    void onPacketReceived(quint16 cmdId, const QByteArray& body);

private:
    void setupUi();
    void applyQSS();
    void updateRoomTable(const QJsonArray& rooms);
    void updateLeaderboard(const QJsonArray& ranks);

    NetworkManager* network_;
    QString sessionId_;
    QJsonObject userInfo_;
    QTimer* fullRefreshTimer_;

    QLabel* welcomeLabel_;
    QLabel* onlineLabel_;
    QLabel* versionLabel_;
    QLabel* userStatsLabel_;
    QPushButton* rankBtn_;
    QPushButton* createRoomBtn_;
    QPushButton* aiDuelBtn_;
    QPushButton* changePwdBtn_;
    QPushButton* logoutBtn_;

    QTableWidget* roomTable_;
    QPushButton* refreshBtn_;

    QTextEdit* chatView_;
    QLineEdit* chatInput_;
    QPushButton* sendBtn_;

    QListView* leaderboardView_;
    QStandardItemModel* leaderboardModel_;
    QWidget* rankPanelContainer_;
};

#endif // LOBBYWIDGET_H
