#pragma once
#include <QApplication>
#include <QMouseEvent>
#include <QStyledItemDelegate>

class ButtonDelegate final : public QStyledItemDelegate {
    Q_OBJECT
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    auto paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const -> void override {
        QStyleOptionButton button;
        button.rect = option.rect.adjusted(4, 3, -4, -3);
        button.text = index.data().toString();
        button.state = QStyle::State_Enabled;
        QApplication::style()->drawControl(QStyle::CE_PushButton, &button, painter);
    }

    auto editorEvent(QEvent* event, QAbstractItemModel* model, const QStyleOptionViewItem& option, const QModelIndex& index) -> bool override {
        if (event->type() == QEvent::MouseButtonRelease && static_cast<QMouseEvent*>(event)->button() == Qt::LeftButton) {
            const auto text = index.data().toString();

            if (text == "Start" || text == "Launch") {
                emit startClicked(index);
                return true;
            }
            if (text == "Stop" || text == "Remove") {
                emit stopClicked(index);
                return true;
            }
        }
        return QStyledItemDelegate::editorEvent(event, model, option, index);
    }

signals:
    void startClicked(const QModelIndex& index) const;
    void stopClicked(const QModelIndex& index) const;
};
