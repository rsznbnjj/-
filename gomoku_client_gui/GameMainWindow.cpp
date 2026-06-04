#include "GameMainWindow.h"
#include "ChangePasswordDialog.h"
#include "network/NetworkManager.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QPainterPath>
#include <QMouseEvent>
#include <QApplication>
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <dwmapi.h>

// Helper: enable Windows DWM shadow for frameless window
static void enableFramelessShadow(HWND hwnd) {
    const MARGINS shadow = {1, 1, 1, 1};
    DwmExtendFrameIntoClientArea(hwnd, &shadow);
}

GameMainWindow::GameMainWindow(NetworkManager* network, QWidget* parent)
    : QMainWindow(parent), network_(network)
{
    setWindowFlags(Qt::FramelessWindowHint | Qt::WindowMinimizeButtonHint |
                   Qt::WindowMaximizeButtonHint);
    setAttribute(Qt::WA_TranslucentBackground);
    resize(900, 640);
    setMinimumSize(680, 480);

    setupUi();
    applyQSS();

    // Enable DWM shadow on Windows
    enableFramelessShadow(reinterpret_cast<HWND>(winId()));

    connect(network_, &NetworkManager::errorOccurred, this, [this](const QString& err) {
        logView_->append(QString("[%1] \u9519\u8bef: %2")
            .arg(QDateTime::currentDateTime().toString("HH:mm:ss")).arg(err));
    });
}

// ============================================================================
// Paint — rounded window frame
// ============================================================================

void GameMainWindow::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    int w = width();
    int h = height();
    int r = 12;

    // ── Outer border ──
    QPainterPath borderPath;
    borderPath.addRoundedRect(QRectF(0, 0, w - 1, h - 1), r, r);

    p.setBrush(QColor(255, 255, 255, 240));
    p.setPen(QPen(QColor(0, 0, 0, 25), 1));
    p.drawPath(borderPath);
}

// ============================================================================
// Native event — window resizing from edges
// ============================================================================

bool GameMainWindow::nativeEvent(const QByteArray& eventType, void* message, long* result) {
    MSG* msg = static_cast<MSG*>(message);
    if (msg->message == WM_NCHITTEST) {
        *result = 0;
        const LONG borderWidth = 6;
        RECT winRect;
        GetWindowRect(msg->hwnd, &winRect);

        int x = GET_X_LPARAM(msg->lParam);
        int y = GET_Y_LPARAM(msg->lParam);

        // Title bar area (top 36px, exclude buttons area)
        int titleBarHeight = 36;
        if (y >= winRect.top && y < winRect.top + titleBarHeight) {
            // Exclude right 140px (button area)
            if (x < winRect.right - 140) {
                *result = HTCAPTION;
                return true;
            }
        }

        // Resize borders
        bool left   = x < winRect.left + borderWidth;
        bool right  = x >= winRect.right - borderWidth;
        bool top    = y < winRect.top + borderWidth;
        bool bottom = y >= winRect.bottom - borderWidth;

        if (top && left)       *result = HTTOPLEFT;
        else if (top && right) *result = HTTOPRIGHT;
        else if (bottom && left)  *result = HTBOTTOMLEFT;
        else if (bottom && right) *result = HTBOTTOMRIGHT;
        else if (top)          *result = HTTOP;
        else if (bottom)       *result = HTBOTTOM;
        else if (left)         *result = HTLEFT;
        else if (right)        *result = HTRIGHT;
        else                   *result = HTCLIENT;

        return true;
    }
    return QMainWindow::nativeEvent(eventType, message, result);
}

// ============================================================================
// UI
// ============================================================================

void GameMainWindow::setupUi() {
    QWidget* central = new QWidget(this);
    central->setObjectName("centralWidget");
    setCentralWidget(central);

    QVBoxLayout* mainLayout = new QVBoxLayout(central);
    mainLayout->setContentsMargins(6, 4, 6, 6);
    mainLayout->setSpacing(0);

    // ── Custom title bar ──
    auto* titleBar = new QWidget();
    titleBar->setObjectName("TitleBar");
    titleBar->setFixedHeight(36);

    auto* titleBarLayout = new QHBoxLayout(titleBar);
    titleBarLayout->setContentsMargins(12, 0, 8, 0);
    titleBarLayout->setSpacing(4);

    welcomeLabel_ = new QLabel(QStringLiteral("\u6b22\u8fce\uff1a--"));
    welcomeLabel_->setObjectName("TitleText");
    titleBarLayout->addWidget(welcomeLabel_);

    userDetailLabel_ = new QLabel("");
    userDetailLabel_->setObjectName("TitleSubText");
    titleBarLayout->addWidget(userDetailLabel_);

    titleBarLayout->addStretch();

    // Buttons area
    changePwdBtn_ = new QPushButton(QStringLiteral("\u4fee\u6539\u5bc6\u7801"));
    changePwdBtn_->setObjectName("TitleBtn");
    connect(changePwdBtn_, &QPushButton::clicked, this, &GameMainWindow::onChangePassword);
    titleBarLayout->addWidget(changePwdBtn_);

    logoutBtn_ = new QPushButton(QStringLiteral("\u9000\u51fa\u767b\u5f55"));
    logoutBtn_->setObjectName("TitleBtnDanger");
    connect(logoutBtn_, &QPushButton::clicked, this, [this]() {
        QJsonObject req;
        req["sessionId"] = sessionId_;
        QByteArray j = QJsonDocument(req).toJson(QJsonDocument::Compact);
        network_->sendPacket(1007, std::vector<uint8_t>(j.begin(), j.end()));
        emit logoutRequested();
    });
    titleBarLayout->addWidget(logoutBtn_);

    titleBarLayout->addSpacing(8);

    // Window control buttons
    minBtn_ = new QPushButton();
    minBtn_->setObjectName("BtnMin");
    minBtn_->setToolTip(QStringLiteral("\u6700\u5c0f\u5316"));
    connect(minBtn_, &QPushButton::clicked, this, &QMainWindow::showMinimized);
    titleBarLayout->addWidget(minBtn_);

    maxBtn_ = new QPushButton();
    maxBtn_->setObjectName("BtnMax");
    maxBtn_->setToolTip(QStringLiteral("\u6700\u5927\u5316"));
    connect(maxBtn_, &QPushButton::clicked, this, [this]() {
        isMaximized() ? showNormal() : showMaximized();
    });
    titleBarLayout->addWidget(maxBtn_);

    closeBtn_ = new QPushButton();
    closeBtn_->setObjectName("BtnClose");
    closeBtn_->setToolTip(QStringLiteral("\u5173\u95ed"));
    connect(closeBtn_, &QPushButton::clicked, this, &QMainWindow::close);
    titleBarLayout->addWidget(closeBtn_);

    mainLayout->addWidget(titleBar);

    // ── Log area ──
    logView_ = new QTextEdit();
    logView_->setReadOnly(true);
    logView_->setFont(QFont("Consolas", 9));
    logView_->setObjectName("LogView");
    mainLayout->addWidget(logView_);
}

// ============================================================================
// QSS
// ============================================================================

void GameMainWindow::applyQSS() {
    setStyleSheet(R"(
        * { font-family: -apple-system, "Segoe UI", "Microsoft YaHei", sans-serif; }
        QWidget#centralWidget { background-color: transparent; }

        QWidget#TitleBar {
            background: transparent;
            border-bottom: 1px solid rgba(0,0,0,0.06);
        }

        QLabel#TitleText {
            font-size: 16px; font-weight: 600; color: #1D1D1F; padding: 0 4px;
        }
        QLabel#TitleSubText {
            font-size: 11px; color: #8E8E93; padding: 0 4px;
        }

        QPushButton#TitleBtn, QPushButton#TitleBtnDanger {
            border: none; border-radius: 6px; padding: 4px 12px;
            font-size: 12px; font-weight: 500;
        }
        QPushButton#TitleBtn {
            background: rgba(0,122,255,0.10); color: #007AFF;
        }
        QPushButton#TitleBtn:hover { background: rgba(0,122,255,0.18); }
        QPushButton#TitleBtnDanger {
            background: rgba(255,59,48,0.08); color: #FF3B30;
        }
        QPushButton#TitleBtnDanger:hover { background: rgba(255,59,48,0.15); }

        QPushButton#BtnClose, QPushButton#BtnMin, QPushButton#BtnMax {
            border-radius: 6px; min-width: 14px; max-width: 14px;
            min-height: 14px; max-height: 14px; border: 1px solid rgba(0,0,0,0.08);
        }
        QPushButton#BtnClose {
            background-color: #FF5F56;
        }
        QPushButton#BtnClose:hover { background-color: #FF3B30; }
        QPushButton#BtnMin {
            background-color: #FFBD2E;
        }
        QPushButton#BtnMin:hover { background-color: #FF9F0A; }
        QPushButton#BtnMax {
            background-color: #28C840;
        }
        QPushButton#BtnMax:hover { background-color: #1DB830; }

        QTextEdit#LogView {
            background: rgba(255,255,255,0.60);
            border: 1px solid rgba(0,0,0,0.08);
            border-radius: 8px;
            padding: 8px;
            font-size: 12px;
            color: #333;
        }
    )");
}

// ============================================================================
// Actions
// ============================================================================

void GameMainWindow::setCurrentUser(const QString& username, const QString& userInfo,
                                     const QString& sessionId) {
    sessionId_ = sessionId;
    welcomeLabel_->setText(QString("\u6b22\u8fce\uff1a%1").arg(username));
    userDetailLabel_->setText(userInfo);
    logView_->append(QString("[%1] \u767b\u5f55\u6210\u529f\uff01\u6b22\u8fce %2")
        .arg(QDateTime::currentDateTime().toString("HH:mm:ss")).arg(username));
}

void GameMainWindow::onChangePassword() {
    ChangePasswordDialog dlg(network_, sessionId_, this);
    dlg.exec();
}
