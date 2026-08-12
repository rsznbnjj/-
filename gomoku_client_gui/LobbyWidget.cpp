#include "LobbyWidget.h"
#include "ChangePasswordDialog.h"
#include "AiDuelWidget.h"
#include "RankItemDelegate.h"
#include "network/NetworkManager.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QDateTime>
#include <QHeaderView>
#include <QScrollBar>
#include <QSplitter>
#include <QFont>
#include <QHBoxLayout>
#include <QVBoxLayout>

// ============================================================================
// Construction
// ============================================================================

LobbyWidget::LobbyWidget(NetworkManager* network, QWidget* parent)
    : QWidget(parent), network_(network)
{
    setupUi();
    applyQSS();

    connect(network_, &NetworkManager::packetReceived,
            this, &LobbyWidget::onPacketReceived);

    connect(network_, &NetworkManager::errorOccurred, this, [this](const QString& err) {
        appendChatMessage(QString::fromUtf8("\u7cfb\u7edf"), QString::fromUtf8("\u9519\u8bef: ") + err);
    });

    fullRefreshTimer_ = new QTimer(this);
    fullRefreshTimer_->setInterval(5 * 60 * 1000);
    connect(fullRefreshTimer_, &QTimer::timeout, this, &LobbyWidget::refreshRoomList);

    connect(refreshBtn_, &QPushButton::clicked, this, &LobbyWidget::onRefreshRooms);
    connect(createRoomBtn_, &QPushButton::clicked, this, [this]() {
        emit createRoomRequested();
    });
    connect(aiDuelBtn_, &QPushButton::clicked, this, [this]() {
        auto* duel = new AiDuelWidget();
        duel->setAttribute(Qt::WA_DeleteOnClose);
        connect(duel, &AiDuelWidget::backToLobby, this, []() {});
        duel->show();
    });
    connect(sendBtn_, &QPushButton::clicked, this, &LobbyWidget::onSendChat);
    connect(chatInput_, &QLineEdit::returnPressed, this, &LobbyWidget::onSendChat);

    connect(logoutBtn_, &QPushButton::clicked, this, [this]() {
        QJsonObject req;
        req["sessionId"] = sessionId_;
        QByteArray j = QJsonDocument(req).toJson(QJsonDocument::Compact);
        network_->sendPacket(1007, std::vector<uint8_t>(j.begin(), j.end()));
        emit logoutRequested();
    });

    connect(changePwdBtn_, &QPushButton::clicked, this, &LobbyWidget::onChangePassword);

    connect(rankBtn_, &QPushButton::clicked, this, [this]() {
        QJsonObject req;
        req["sessionId"] = sessionId_;
        QByteArray j = QJsonDocument(req).toJson(QJsonDocument::Compact);
        network_->sendPacket(2007, std::vector<uint8_t>(j.begin(), j.end()));
        if (rankPanelContainer_) {
            rankPanelContainer_->setVisible(!rankPanelContainer_->isVisible());
        }
    });
}

// ============================================================================
// UI Setup
// ============================================================================

void LobbyWidget::setupUi() {
    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(24, 20, 24, 24);
    mainLayout->setSpacing(16);

    // ═══ Header panel ═══
    auto* header = new QWidget();
    header->setObjectName("HeaderPanel");
    auto* headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(24, 16, 24, 16);
    headerLayout->setSpacing(16);

    auto* headerLeft = new QVBoxLayout();
    headerLeft->setSpacing(6);

    welcomeLabel_ = new QLabel(QStringLiteral("\u6e38\u620f\u5927\u5385"));
    welcomeLabel_->setObjectName("WelcomeLabel");
    headerLeft->addWidget(welcomeLabel_);

    auto* statsRow = new QHBoxLayout();
    statsRow->setSpacing(20);
    onlineLabel_ = new QLabel(QString::fromUtf8("\u25cf \u5f53\u524d\u5728\u7ebf: --"));
    onlineLabel_->setObjectName("OnlineLabel");
    statsRow->addWidget(onlineLabel_);

    versionLabel_ = new QLabel(QString::fromUtf8("\u7248\u672c: v1.0.0"));
    versionLabel_->setObjectName("VersionLabel");
    statsRow->addWidget(versionLabel_);

    userStatsLabel_ = new QLabel("");
    userStatsLabel_->setObjectName("StatsLabel");
    statsRow->addWidget(userStatsLabel_);

    headerLeft->addLayout(statsRow);
    headerLayout->addLayout(headerLeft);
    headerLayout->addStretch();

    rankBtn_ = new QPushButton(QString::fromUtf8("\U0001f3c6 \u5929\u68af\u699c"));
    rankBtn_->setObjectName("HeaderBtn");
    headerLayout->addWidget(rankBtn_);

    createRoomBtn_ = new QPushButton(QString::fromUtf8("+ \u521b\u5efa\u623f\u95f4"));
    createRoomBtn_->setObjectName("CreateRoomBtn");
    headerLayout->addWidget(createRoomBtn_);

    aiDuelBtn_ = new QPushButton(QString::fromUtf8("\U0001f3ae \u4eba\u673a\u5bf9\u6218"));
    aiDuelBtn_->setObjectName("AiDuelBtn");
    headerLayout->addWidget(aiDuelBtn_);

    changePwdBtn_ = new QPushButton(QString::fromUtf8("\U0001f510 \u4fee\u6539\u5bc6\u7801"));
    changePwdBtn_->setObjectName("HeaderBtn");
    headerLayout->addWidget(changePwdBtn_);

    logoutBtn_ = new QPushButton(QString::fromUtf8("\u9000\u51fa\u8d26\u53f7"));
    logoutBtn_->setObjectName("LogoutBtn");
    headerLayout->addWidget(logoutBtn_);

    mainLayout->addWidget(header);

    // ═══ Main content: rooms (left) + chat (mid) + leaderboard (right) ═══
    auto* splitter = new QSplitter(Qt::Horizontal);
    splitter->setHandleWidth(2);

    // ── Left: Room list ──
    auto* leftPanel = new QWidget();
    leftPanel->setObjectName("ContentPanel");
    auto* leftLayout = new QVBoxLayout(leftPanel);
    leftLayout->setContentsMargins(20, 20, 20, 20);
    leftLayout->setSpacing(12);

    auto* roomHeader = new QHBoxLayout();
    auto* roomLabel = new QLabel(QString::fromUtf8("\U0001f4e2 \u516c\u5f00\u623f\u95f4\u5217\u8868"));
    roomLabel->setObjectName("SectionTitle");
    roomHeader->addWidget(roomLabel);
    roomHeader->addStretch();
    refreshBtn_ = new QPushButton(QString::fromUtf8("\u5237\u65b0"));
    refreshBtn_->setObjectName("RefreshBtn");
    roomHeader->addWidget(refreshBtn_);
    leftLayout->addLayout(roomHeader);

    roomTable_ = new QTableWidget(0, 5);
    roomTable_->setObjectName("RoomTable");
    roomTable_->setHorizontalHeaderLabels({
        QString::fromUtf8("\u623f\u95f4ID"),
        QString::fromUtf8("\u623f\u95f4\u540d\u5b57"),
        QString::fromUtf8("\u623f\u95f4\u5bb9\u91cf"),
        QString::fromUtf8("\u5f53\u524d\u72b6\u6001"),
        QString::fromUtf8("\u64cd\u4f5c")
    });
    roomTable_->horizontalHeader()->setStretchLastSection(false);
    roomTable_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    roomTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    roomTable_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    roomTable_->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    roomTable_->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    roomTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
    roomTable_->setSelectionMode(QAbstractItemView::SingleSelection);
    roomTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    roomTable_->verticalHeader()->setVisible(false);
    roomTable_->setShowGrid(false);
    roomTable_->setFocusPolicy(Qt::NoFocus);

    connect(roomTable_, &QTableWidget::cellDoubleClicked, this, [this](int row, int) {
        auto* item = roomTable_->item(row, 0);
        if (item) {
            QString cleanId = item->text().replace("#", "");
            uint64_t roomId = cleanId.toULongLong();
            emit joinRoomRequested(roomId);
        }
    });
    leftLayout->addWidget(roomTable_);

    // ── Mid: Chat ──
    auto* chatPanel = new QWidget();
    chatPanel->setObjectName("ContentPanel");
    auto* chatLayout = new QVBoxLayout(chatPanel);
    chatLayout->setContentsMargins(20, 20, 20, 20);
    chatLayout->setSpacing(12);

    auto* chatLabel = new QLabel(QString::fromUtf8("\U0001f4ac \u5927\u5385\u5728\u7ebf\u4ea4\u6d41"));
    chatLabel->setObjectName("SectionTitle");
    chatLayout->addWidget(chatLabel);

    chatView_ = new QTextEdit();
    chatView_->setReadOnly(true);
    chatView_->setObjectName("ChatView");
    chatView_->setFont(QFont("Microsoft YaHei", 9));
    chatLayout->addWidget(chatView_);

    auto* chatInputLayout = new QHBoxLayout();
    chatInputLayout->setSpacing(10);
    chatInput_ = new QLineEdit();
    chatInput_->setObjectName("ChatInput");
    chatInput_->setPlaceholderText(QString::fromUtf8("\u53d1\u9001\u6d88\u606f\u7ed9\u5927\u5385\u73a9\u5bb6..."));
    chatInputLayout->addWidget(chatInput_);
    sendBtn_ = new QPushButton(QString::fromUtf8("\u53d1\u9001"));
    sendBtn_->setObjectName("SendBtn");
    chatInputLayout->addWidget(sendBtn_);
    chatLayout->addLayout(chatInputLayout);

    // ── Right: Leaderboard with Custom Delegate ──
    rankPanelContainer_ = new QWidget();
    rankPanelContainer_->setObjectName("ContentPanel");
    auto* rankLayout = new QVBoxLayout(rankPanelContainer_);
    rankLayout->setContentsMargins(20, 20, 20, 20);
    rankLayout->setSpacing(12);

    auto* rankHeader = new QHBoxLayout();
    auto* rankTitle = new QLabel(QString::fromUtf8("\U0001f525 \u5929\u68af\u5b9e\u65f6\u6392\u884c\u699c"));
    rankTitle->setObjectName("SectionTitle");
    rankHeader->addWidget(rankTitle);
    rankHeader->addStretch();
    rankLayout->addLayout(rankHeader);

    leaderboardView_ = new QListView();
    leaderboardView_->setObjectName("LeaderboardList");
    leaderboardModel_ = new QStandardItemModel(this);
    leaderboardView_->setModel(leaderboardModel_);

    auto* rankDelegate = new RankItemDelegate(this);
    leaderboardView_->setItemDelegate(rankDelegate);

    connect(leaderboardView_, &QListView::doubleClicked, this, [this](const QModelIndex& index) {
        QString user = index.data(RankItemDelegate::UsernameRole).toString();
        chatInput_->setText(QString("@%1 ").arg(user));
        chatInput_->setFocus();
    });

    rankLayout->addWidget(leaderboardView_);

    splitter->addWidget(leftPanel);
    splitter->addWidget(chatPanel);
    splitter->addWidget(rankPanelContainer_);

    splitter->setStretchFactor(0, 4);
    splitter->setStretchFactor(1, 3);
    splitter->setStretchFactor(2, 3);
    mainLayout->addWidget(splitter);

    rankPanelContainer_->setVisible(true);
}

// ============================================================================
// QSS
// ============================================================================

void LobbyWidget::applyQSS() {
    setStyleSheet(R"(
        * { font-family: "Segoe UI", "Microsoft YaHei", sans-serif; }
        LobbyWidget { background-color: #1a1a22; }

        QSplitter::handle { background-color: #2a2a35; }

        QWidget#HeaderPanel {
            background-color: #21212c;
            border: 1px solid #2d2d3a;
            border-radius: 12px;
        }
        QLabel#WelcomeLabel {
            font-size: 20px; font-weight: 700; color: #f4f4f7;
        }
        QLabel#OnlineLabel {
            font-size: 13px; font-weight: bold; color: #34c759;
        }
        QLabel#VersionLabel {
            font-size: 12px; color: #6e6e80; background-color: #2c2c38;
            padding: 2px 8px; border-radius: 4px;
        }
        QLabel#StatsLabel {
            font-size: 13px; color: #a4a4b2; font-weight: 500;
        }

        QWidget#ContentPanel {
            background-color: #21212c;
            border: 1px solid #2d2d3a;
            border-radius: 12px;
        }

        QLabel#SectionTitle {
            font-size: 16px; font-weight: 700; color: #f4f4f7;
            padding-bottom: 2px;
        }

        QPushButton#HeaderBtn {
            background-color: #2e2e3e; color: #dfdfe6; border: 1px solid #3d3d52;
            border-radius: 6px; padding: 7px 14px; font-size: 13px; font-weight: 600;
        }
        QPushButton#HeaderBtn:hover { background-color: #38384c; border-color: #4c4c66; }
        QPushButton#HeaderBtn:pressed { background-color: #252533; }

        QPushButton#CreateRoomBtn {
            background-color: #34c759; color: #fff; border: none;
            border-radius: 6px; padding: 7px 16px; font-size: 13px; font-weight: 700;
        }
        QPushButton#CreateRoomBtn:hover { background-color: #30b14f; }
        QPushButton#CreateRoomBtn:pressed { background-color: #21903c; }

        QPushButton#AiDuelBtn {
            background-color: #007AFF; color: #fff; border: none;
            border-radius: 6px; padding: 7px 16px; font-size: 13px; font-weight: 700;
        }
        QPushButton#AiDuelBtn:hover { background-color: #0062CC; }
        QPushButton#AiDuelBtn:pressed { background-color: #004999; }

        QPushButton#LogoutBtn {
            background-color: transparent; color: #ff3b30; border: 1px solid #ff3b30;
            border-radius: 6px; padding: 6px 14px; font-size: 13px; font-weight: 600;
        }
        QPushButton#LogoutBtn:hover { background-color: rgba(255,59,48,0.1); }
        QPushButton#LogoutBtn:pressed { background-color: rgba(255,59,48,0.2); }

        QPushButton#RefreshBtn {
            background-color: #2e2e3e; color: #dfdfe6; border: 1px solid #3d3d52;
            border-radius: 6px; padding: 5px 12px; font-size: 12px; font-weight: 600;
        }
        QPushButton#RefreshBtn:hover { background-color: #38384c; }

        QTableWidget#RoomTable {
            background-color: #171720; border: 1px solid #282835; border-radius: 8px;
            font-size: 13px; color: #dfdfe6; outline: none;
        }
        QTableWidget#RoomTable::item {
            padding: 10px 12px; border-bottom: 1px solid #20202a;
        }
        QTableWidget#RoomTable::item:selected {
            background-color: #2e2e3e; color: #f4f4f7;
        }
        QHeaderView::section {
            background-color: #21212c; color: #a4a4b2; border: none;
            border-bottom: 2px solid #2d2d3a; padding: 10px 12px;
            font-size: 12px; font-weight: 700; text-transform: uppercase;
        }

        QScrollBar:vertical {
            background-color: #171720; width: 8px; margin: 0; border-radius: 4px;
        }
        QScrollBar::handle:vertical {
            background-color: #2e2e3e; min-height: 20px; border-radius: 4px;
        }
        QScrollBar::handle:vertical:hover { background-color: #3e3e52; }
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }

        QTextEdit#ChatView {
            background-color: #171720; border: 1px solid #282835; border-radius: 8px;
            padding: 12px; font-size: 13px; color: #e4e4e9; line-height: 1.5;
        }
        QLineEdit#ChatInput {
            background-color: #1c1c26; border: 1px solid #2d2d3c; border-radius: 8px;
            padding: 10px 14px; font-size: 13px; color: #dfdfe6;
        }
        QLineEdit#ChatInput:focus { border-color: #34c759; background-color: #1e1e2a; }
        QLineEdit#ChatInput::placeholder { color: #5a5a6e; }

        QPushButton#SendBtn {
            background-color: #34c759; color: #fff; border: none;
            border-radius: 8px; padding: 8px 18px; font-size: 13px; font-weight: 700;
        }
        QPushButton#SendBtn:hover { background-color: #30b14f; }

        QListView#LeaderboardList {
            background-color: #171720; border: 1px solid #282835; border-radius: 8px;
            outline: none; padding: 4px 0px;
        }
    )");
}

// ============================================================================
// Session management
// ============================================================================

void LobbyWidget::setSessionInfo(const QString& sessionId, const QJsonObject& userInfo) {
    sessionId_ = sessionId;
    userInfo_ = userInfo;

    QString username = userInfo["username"].toString();
    welcomeLabel_->setText(QString::fromUtf8("\u6e38\u620f\u5927\u5385  \u6b22\u8fce, %1").arg(username));

    userStatsLabel_->setText(QString::fromUtf8(
        "\U0001f3c6 \u79ef\u5206: %1  |  \U0001f525 \u80dc:%2  |  \u26a1 \u8d1f:%3  |  \U0001f4b0 \u91d1\u5e01: %4")
        .arg(userInfo["rating"].toInt())
        .arg(userInfo["wins"].toInt())
        .arg(userInfo["losses"].toInt())
        .arg(userInfo["coins"].toInt()));

    refreshRoomList();
    fullRefreshTimer_->start();

    QJsonObject req;
    req["sessionId"] = sessionId_;
    QByteArray j = QJsonDocument(req).toJson(QJsonDocument::Compact);
    network_->sendPacket(2007, std::vector<uint8_t>(j.begin(), j.end()));
}

// ============================================================================
// Room list
// ============================================================================

void LobbyWidget::refreshRoomList() {
    QJsonObject req;
    req["sessionId"] = sessionId_;
    req["page"] = 1;
    req["pageSize"] = 20;
    QByteArray j = QJsonDocument(req).toJson(QJsonDocument::Compact);
    network_->sendPacket(2001, std::vector<uint8_t>(j.begin(), j.end()));
}

void LobbyWidget::onRefreshRooms() {
    refreshRoomList();
}

void LobbyWidget::updateRoomTable(const QJsonArray& rooms) {
    roomTable_->setRowCount(0);
    for (const auto& r : rooms) {
        QJsonObject room = r.toObject();
        int row = roomTable_->rowCount();
        roomTable_->insertRow(row);

        auto* idItem = new QTableWidgetItem(QString("#%1").arg(room["roomId"].toInt()));
        idItem->setTextAlignment(Qt::AlignCenter);
        idItem->setForeground(QColor("#7a7a8f"));
        idItem->setFont(QFont("JetBrains Mono", 9, QFont::Bold));
        roomTable_->setItem(row, 0, idItem);

        QString name = room["name"].toString();
        if (name.isEmpty()) name = QString::fromUtf8("\u8054\u673a\u623f\u95f4 #%1").arg(room["roomId"].toInt());
        auto* nameItem = new QTableWidgetItem(name);
        nameItem->setFont(QFont("Microsoft YaHei", 9, QFont::Bold));
        roomTable_->setItem(row, 1, nameItem);

        auto* countItem = new QTableWidgetItem(
            QString("%1 / %2").arg(room["playerCount"].toInt()).arg(room["maxPlayers"].toInt()));
        countItem->setTextAlignment(Qt::AlignCenter);
        countItem->setFont(QFont("JetBrains Mono", 9));
        roomTable_->setItem(row, 2, countItem);

        int status = room["status"].toInt();
        QString statusText;
        QColor statusBg;
        switch (status) {
            case 0: statusText = QString::fromUtf8("\u7b49\u5f85\u52a0\u5165"); statusBg = QColor("#34c759"); break;
            case 1: statusText = QString::fromUtf8("\u6e38\u620f\u8fdb\u884c\u4e2d"); statusBg = QColor("#ff3b30"); break;
            case 2: statusText = QString::fromUtf8("\u7ed3\u7b97\u4e2d"); statusBg = QColor("#ff9500"); break;
            default: statusText = QString::fromUtf8("\u5df2\u5173\u95ed"); statusBg = QColor("#8e8e93");
        }
        auto* statusItem = new QTableWidgetItem(statusText);
        statusItem->setTextAlignment(Qt::AlignCenter);
        statusItem->setForeground(statusBg);
        statusItem->setFont(QFont("Microsoft YaHei", 9, QFont::Bold));
        roomTable_->setItem(row, 3, statusItem);

        auto* joinWidget = new QWidget();
        auto* joinLayout = new QHBoxLayout(joinWidget);
        joinLayout->setContentsMargins(6, 4, 6, 4);
        joinLayout->setSpacing(0);
        joinLayout->addStretch();

        auto* joinBtn = new QPushButton(QString::fromUtf8("\u52a0\u5165\u623f\u95f4"));
        joinBtn->setObjectName("TableJoinBtn");
        joinBtn->setStyleSheet(
            "QPushButton#TableJoinBtn {"
            "  background-color: #2e2e3e;"
            "  color: #dfdfe6;"
            "  border: 1px solid #3d3d52;"
            "  border-radius: 4px;"
            "  padding: 4px 12px;"
            "  font-size: 11px;"
            "  font-weight: bold;"
            "}"
            "QPushButton#TableJoinBtn:hover {"
            "  background-color: #34c759;"
            "  color: #ffffff;"
            "  border-color: #34c759;"
            "}"
        );
        uint64_t rid = room["roomId"].toInt();
        connect(joinBtn, &QPushButton::clicked, this, [this, rid]() { emit joinRoomRequested(rid); });
        joinLayout->addWidget(joinBtn);
        joinLayout->addStretch();
        roomTable_->setCellWidget(row, 4, joinWidget);
    }

    if (rooms.isEmpty()) {
        roomTable_->setRowCount(1);
        auto* emptyItem = new QTableWidgetItem(QString::fromUtf8("\U0001f4e1 \u5927\u5385\u5f53\u524d\u6ca1\u6709\u516c\u5f00\u7684\u6e38\u620f\u623f\u95f4, \u5feb\u53bb\u521b\u5efa\u4e00\u4e2a\u5427\uff01"));
        emptyItem->setTextAlignment(Qt::AlignCenter);
        emptyItem->setForeground(QColor("#7a7a8f"));
        roomTable_->setItem(0, 0, emptyItem);
        roomTable_->setSpan(0, 0, 1, 5);
        roomTable_->verticalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    }
}

// ============================================================================
// Leaderboard
// ============================================================================

void LobbyWidget::updateLeaderboard(const QJsonArray& ranks) {
    leaderboardModel_->clear();

    for (int i = 0; i < ranks.size(); ++i) {
        QJsonObject r = ranks[i].toObject();

        QStandardItem* item = new QStandardItem();

        item->setData(r["rank"].toInt(), RankItemDelegate::RankNumRole);
        item->setData(r["username"].toString(), RankItemDelegate::UsernameRole);
        item->setData(r["rating"].toInt(), RankItemDelegate::RatingRole);
        item->setData(r["wins"].toInt(), RankItemDelegate::WinsRole);
        item->setData(r["losses"].toInt(), RankItemDelegate::LossesRole);
        item->setData(r["coins"].toInt(), RankItemDelegate::CoinsRole);

        item->setData(r["username"].toString(), Qt::DisplayRole);

        leaderboardModel_->appendRow(item);
    }
}

// ============================================================================
// Chat
// ============================================================================

void LobbyWidget::appendChatMessage(const QString& username, const QString& message) {
    QString timeStr = QDateTime::currentDateTime().toString("HH:mm:ss");

    QString formattedMsg;
    if (username == "System" || username == QString::fromUtf8("\u7cfb\u7edf")) {
        formattedMsg = QString("<span style='color: #8e8e93;'>[%1]</span> <span style='color: #ff9500; font-weight: bold;'>[\u7cfb\u7edf\u63d0\u793a]</span> <span style='color: #dfdfe6;'>%2</span>")
                .arg(timeStr, message);
    } else {
        formattedMsg = QString("<span style='color: #8e8e93;'>[%1]</span> <span style='color: #34c759; font-weight: bold;'>%2</span>: <span style='color: #f4f4f7;'>%3</span>")
                .arg(timeStr, username, message);
    }

    chatView_->append(formattedMsg);
    chatView_->verticalScrollBar()->setValue(chatView_->verticalScrollBar()->maximum());
}

void LobbyWidget::onSendChat() {
    QString msg = chatInput_->text().trimmed();
    if (msg.isEmpty()) return;

    QJsonObject req;
    req["sessionId"] = sessionId_;
    req["message"] = msg;
    QByteArray j = QJsonDocument(req).toJson(QJsonDocument::Compact);
    network_->sendPacket(2004, std::vector<uint8_t>(j.begin(), j.end()));

    chatInput_->clear();
}

void LobbyWidget::updateOnlineCount(int count) {
    onlineLabel_->setText(QString::fromUtf8("\u25cf \u5728\u7ebf\u4eba\u6570: %1 \u4ef6").arg(count));
}

void LobbyWidget::onChangePassword() {
    ChangePasswordDialog dlg(network_, sessionId_, this);
    dlg.exec();
}

// ============================================================================
// Packet handler
// ============================================================================

void LobbyWidget::onPacketReceived(quint16 cmdId, const QByteArray& body) {
    if (cmdId == 2001) {
        auto doc = QJsonDocument::fromJson(body);
        auto obj = doc.object();
        if (obj["code"].toInt() == 0) {
            updateRoomTable(obj["rooms"].toArray());
            if (obj.contains("version")) {
                versionLabel_->setText(QString::fromUtf8("\u7248\u672c: v%1.0").arg(obj["version"].toInt()));
            }
        }
    } else if (cmdId == 2002) {
        refreshRoomList();
    } else if (cmdId == 2003) {
        auto doc = QJsonDocument::fromJson(body);
        updateOnlineCount(doc.object()["count"].toInt());
    } else if (cmdId == 2005) {
        auto doc = QJsonDocument::fromJson(body);
        auto obj = doc.object();
        appendChatMessage(obj["username"].toString(), obj["message"].toString());
    } else if (cmdId == 2007) {
        auto doc = QJsonDocument::fromJson(body);
        auto obj = doc.object();
        QJsonArray ranks = obj["ranks"].toArray();
        updateLeaderboard(ranks);
    }
}
