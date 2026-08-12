#include "RankItemDelegate.h"
#include <QLinearGradient>
#include <QPainter>
#include <QFont>

RankItemDelegate::RankItemDelegate(QObject *parent)
    : QStyledItemDelegate(parent)
{
}

QSize RankItemDelegate::sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    Q_UNUSED(index);
    return QSize(option.rect.width(), 56);
}

void RankItemDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->setRenderHint(QPainter::TextAntialiasing, true);

    int rank = index.data(RankNumRole).toInt();
    QString username = index.data(UsernameRole).toString();
    int rating = index.data(RatingRole).toInt();
    int wins = index.data(WinsRole).toInt();
    int coins = index.data(CoinsRole).toInt();

    QRect rect = option.rect;
    QRect cardRect = rect.adjusted(10, 4, -10, -4);
    bool isSelected = option.state & QStyle::State_Selected;
    bool isHovered = option.state & QStyle::State_MouseOver;

    // ── 1. Card Background ──
    QColor bgColor;
    QPen borderPen;
    borderPen.setWidth(1);

    if (isSelected) {
        bgColor = QColor("#224d35");
        borderPen.setColor(QColor("#4CAF50"));
    } else if (isHovered) {
        bgColor = QColor("#333342");
        borderPen.setColor(QColor("#555566"));
    } else {
        if (rank == 1) {
            bgColor = QColor("#2D271E");
            borderPen.setColor(QColor("#B8860B"));
        } else if (rank == 2) {
            bgColor = QColor("#25272C");
            borderPen.setColor(QColor("#708090"));
        } else if (rank == 3) {
            bgColor = QColor("#28231E");
            borderPen.setColor(QColor("#8B5A2B"));
        } else {
            bgColor = QColor("#242430");
            borderPen.setColor(QColor("#3d3d4a"));
        }
    }

    painter->setPen(borderPen);
    painter->setBrush(QBrush(bgColor));
    painter->drawRoundedRect(cardRect, 6, 6);

    // ── 2. Rank Medal ──
    int rankCircleRadius = 14;
    QPoint rankCenter(cardRect.left() + 24, cardRect.center().y());

    if (rank >= 1 && rank <= 3) {
        QRadialGradient gradient(rankCenter, rankCircleRadius);
        QColor circleColor, textColor;

        if (rank == 1) {
            gradient.setColorAt(0, QColor("#FFD700"));
            gradient.setColorAt(1, QColor("#B8860B"));
            textColor = QColor("#1e1e24");
        } else if (rank == 2) {
            gradient.setColorAt(0, QColor("#E0E0E0"));
            gradient.setColorAt(1, QColor("#708090"));
            textColor = QColor("#1e1e24");
        } else {
            gradient.setColorAt(0, QColor("#CD7F32"));
            gradient.setColorAt(1, QColor("#8B5A2B"));
            textColor = QColor("#FFFFFF");
        }

        painter->setPen(Qt::NoPen);
        painter->setBrush(QBrush(gradient));
        painter->drawEllipse(rankCenter, rankCircleRadius, rankCircleRadius);

        painter->setPen(textColor);
        QFont rankFont = painter->font();
        rankFont.setBold(true);
        rankFont.setPointSize(10);
        painter->setFont(rankFont);
        painter->drawText(QRect(rankCenter.x() - 10, rankCenter.y() - 10, 20, 20),
                          Qt::AlignCenter, QString::number(rank));
    } else {
        painter->setPen(QColor("#7a7a8f"));
        QFont rankFont = painter->font();
        rankFont.setBold(false);
        rankFont.setPointSize(10);
        painter->setFont(rankFont);
        painter->drawText(QRect(rankCenter.x() - 15, rankCenter.y() - 10, 30, 20),
                          Qt::AlignCenter, QString::number(rank));
    }

    // ── 3. Avatar ──
    int avatarRadius = 12;
    QPoint avatarCenter(cardRect.left() + 62, cardRect.center().y());
    painter->setPen(Qt::NoPen);
    painter->setBrush(QBrush(QColor("#4a4a5e")));
    painter->drawEllipse(avatarCenter, avatarRadius, avatarRadius);

    painter->setPen(QColor("#ffffff"));
    QFont avFont = painter->font();
    avFont.setBold(true);
    avFont.setPointSize(9);
    painter->setFont(avFont);
    QString initials = username.isEmpty() ? "?" : username.left(1).toUpper();
    painter->drawText(QRect(avatarCenter.x() - 10, avatarCenter.y() - 10, 20, 20),
                      Qt::AlignCenter, initials);

    // ── 4. Username + stats ──
    int textLeft = cardRect.left() + 85;
    painter->setPen(QColor("#e4e4e9"));
    QFont nameFont = painter->font();
    nameFont.setBold(true);
    nameFont.setPointSize(10);
    painter->setFont(nameFont);
    int nameY = cardRect.top() + 10;
    painter->drawText(textLeft, nameY, cardRect.width() - 200, 20, Qt::AlignLeft, username);

    painter->setPen(QColor("#7a7a8f"));
    QFont detailFont = painter->font();
    detailFont.setPointSize(8);
    detailFont.setBold(false);
    painter->setFont(detailFont);
    QString detailsText = QString::fromUtf8("\u80dc\u573a: %1   \u91d1\u5e01: %2").arg(wins).arg(coins);
    painter->drawText(textLeft, nameY + 20, cardRect.width() - 200, 16, Qt::AlignLeft, detailsText);

    // ── 5. Rating badge ──
    int ratingWidth = 72;
    int ratingLeft = cardRect.right() - ratingWidth - 14;
    QRect badgeRect(ratingLeft, cardRect.center().y() - 10, ratingWidth, 20);

    QColor ratingColor;
    if (rank == 1) ratingColor = QColor("#FFD700");
    else if (rank == 2) ratingColor = QColor("#A9A9A9");
    else if (rank == 3) ratingColor = QColor("#CD7F32");
    else ratingColor = QColor("#54a557");

    painter->setPen(ratingColor);
    painter->setBrush(QBrush(QColor(ratingColor.red(), ratingColor.green(), ratingColor.blue(), 25)));
    painter->drawRoundedRect(badgeRect, 4, 4);

    QFont scoreFont = painter->font();
    scoreFont.setBold(true);
    scoreFont.setPointSize(9);
    painter->setFont(scoreFont);
    painter->setPen(ratingColor);
    painter->drawText(badgeRect, Qt::AlignCenter, QString("%1 LP").arg(rating));

    painter->restore();
}
