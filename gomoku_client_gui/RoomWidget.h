#ifndef ROOMWIDGET_H
#define ROOMWIDGET_H

#include <QWidget>
#include <QLabel>
#include <QTextEdit>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>

class NetworkManager;

class RoomWidget : public QWidget {
    Q_OBJECT
public:
    explicit RoomWidget(NetworkManager* network, const QString& sessionId,
                        uint64_t roomId, QWidget* parent = nullptr);
    void startGame(uint64_t blackUid, uint64_t whiteUid);

signals:
    void backToLobby();

private:
    void setupUi();
    void applyQSS();
    void paintBoard(QPainter& p);
    void paintEvent(QPaintEvent*) override;
    void mouseReleaseEvent(QMouseEvent*) override;
    void onPacket(quint16 cmdId, const QByteArray& body);
    void placeStone(int x, int y, int color);
    void sendPlaceStone(int x, int y);
    void sendReady();
    void sendLeave();
    void appendChat(const QString& user, const QString& msg);

    NetworkManager* network_;
    QString sessionId_;
    uint64_t roomId_;
    uint64_t myUid_ = 0;
    uint64_t blackUid_ = 0, whiteUid_ = 0;
    int myColor_ = 0;
    bool gameStarted_ = false;
    bool myTurn_ = false;
    int board_[15][15] = {};
    int lastX_ = -1, lastY_ = -1;

    QLabel* titleLabel_;
    QLabel* statusLabel_;
    QLabel* opponentLabel_;
    QTextEdit* chatView_;
    QLineEdit* chatInput_;
    QPushButton* readyBtn_;
    QPushButton* leaveBtn_;
    QPushButton* sendBtn_;
};

#endif
