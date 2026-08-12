#ifndef RANKITEMDELEGATE_H
#define RANKITEMDELEGATE_H

#include <QStyledItemDelegate>

class RankItemDelegate : public QStyledItemDelegate
{
    Q_OBJECT

public:
    explicit RankItemDelegate(QObject *parent = nullptr);

    enum RankRoles {
        RankNumRole = Qt::UserRole + 1,
        UsernameRole = Qt::UserRole + 2,
        RatingRole = Qt::UserRole + 3,
        WinsRole = Qt::UserRole + 4,
        LossesRole = Qt::UserRole + 5,
        CoinsRole = Qt::UserRole + 6
    };

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override;

    QSize sizeHint(const QStyleOptionViewItem &option,
                   const QModelIndex &index) const override;
};

#endif // RANKITEMDELEGATE_H
