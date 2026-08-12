#ifndef AIDUELWIDGET_H
#define AIDUELWIDGET_H

#include <QWidget>
#include <QComboBox>
#include <QPushButton>
#include <QLabel>
#include <QTimer>
#include <QMouseEvent>
#include <QPoint>
#include <vector>

class AiDuelWidget : public QWidget {
    Q_OBJECT
public:
    explicit AiDuelWidget(QWidget* parent = nullptr);

signals:
    void backToLobby();

private:
    // Board
    static const int BOARD_SIZE = 19;
    static const int CELL_SIZE = 30;
    static const int MARGIN = 40;
    int boardSizePx() const { return MARGIN * 2 + CELL_SIZE * (BOARD_SIZE - 1); }

    void paintBoard(QWidget* target);
    void boardClicked(QPoint pos);

    // Board widget (inner class for mouse handling)
    class BoardArea : public QWidget {
    public:
        AiDuelWidget* duel;
        explicit BoardArea(AiDuelWidget* d, QWidget* p) : QWidget(p), duel(d) {
            setFixedSize(d->boardSizePx(), d->boardSizePx());
            setMouseTracking(true);
        }
    protected:
        void paintEvent(QPaintEvent*) override { duel->paintBoard(this); }
        void mousePressEvent(QMouseEvent* e) override { e->accept(); }
        void mouseReleaseEvent(QMouseEvent* e) override { duel->boardClicked(e->pos()); e->accept(); }
    };
    friend class BoardArea;

    // Enums
    enum Player { None = 0, Black = 1, White = 2 };
    enum Difficulty { Beginner, Intermediate, Advanced };
    enum GameState { Idle, Playing, BlackWins, WhiteWins, Draw };

    // AI
    struct Move { int x, y; };
    int evaluateCell(int x, int y, Player color);
    int getDirectionScore(int x, int y, Player color, int dx, int dy);
    Move getBestMove(Player aiColor);
    Move getRandomNearbyMove();
    Move getMinimaxMove(Player aiColor, int depth);
    int minimax(int depth, bool isMax, Player aiColor, int alpha, int beta);
    bool checkWin(int x, int y, Player color);
    void aiMove();

    // UI
    void setupUi();
    void applyQSS();
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void resetGame();
    void startGame();
    void placeStone(int x, int y, Player p);
    bool isValidPos(int x, int y) const;

    // Game state
    std::vector<std::vector<Player>> board_;
    Player currentPlayer_ = Black;
    Player humanColor_ = Black;
    Player aiColor_ = White;
    GameState state_ = Idle;
    Difficulty difficulty_ = Intermediate;
    int lastX_ = -1, lastY_ = -1;
    std::vector<Move> history_;

    // Controls
    QPushButton* closeBtn_;
    QPushButton* minBtn_;
    QLabel* statusLabel_;
    QComboBox* difficultyCombo_;
    QComboBox* colorCombo_;
    QPushButton* startBtn_;
    QPushButton* undoBtn_;
    QPushButton* backBtn_;
    QTimer* aiTimer_;
    BoardArea* boardArea_ = nullptr;
    QPoint dragPosition_;
};

#endif
