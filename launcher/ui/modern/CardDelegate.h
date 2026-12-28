// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#pragma once

#include <QIcon>
#include <QPersistentModelIndex>
#include <QStyledItemDelegate>
#include <functional>
#include <optional>

class QTreeView;

/// Shows each row of a tree as a card with a picture and two lines, instead of in columns
class CardDelegate : public QStyledItemDelegate {
    Q_OBJECT
   public:
    /// Small picture before the second line
    struct Mark {
        QIcon icon;
        QString text;
    };
    struct Card {
        QIcon icon;
        QString title;
        QString details;
        QList<Mark> marks;
        /// At the right
        QString trailing;
        QString toolTip;
        /// Whether something is wrong with it
        bool warning = false;
        /// Without a value there is not a switch
        std::optional<bool> enabled;
        /// Without a value there is not a lock
        std::optional<bool> locked;
    };

    /// Prepares the view to show only the given column. Has to be called after it has a model.
    CardDelegate(QTreeView* view, int column, std::function<Card(const QModelIndex&)> card);

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    bool helpEvent(QHelpEvent* event, QAbstractItemView* view, const QStyleOptionViewItem& option, const QModelIndex& index) override;

    static constexpr int PictureSize = 36;

   signals:
    void switchClicked(const QModelIndex& index);
    void lockClicked(const QModelIndex& index);

   protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

   private:
    enum class Part { None, Switch, Lock };
    Part partAt(const QPoint& position, const QModelIndex& index) const;
    void setHovered(const QModelIndex& index, Part part);

    QTreeView* m_view;
    std::function<Card(const QModelIndex&)> m_card;
    QPersistentModelIndex m_pressed;
    Part m_pressedPart = Part::None;
    QPersistentModelIndex m_hovered;
    Part m_hoveredPart = Part::None;
};
