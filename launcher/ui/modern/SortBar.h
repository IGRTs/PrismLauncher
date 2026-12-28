// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#pragma once

#include <QList>
#include <QWidget>

class QSortFilterProxyModel;
class QToolButton;
class QTreeView;

/// What a list without a header can be sorted by, always in sight. Choosing the current one again inverts the order.
class SortBar : public QWidget {
    Q_OBJECT
   public:
    struct Option {
        /// What the choice is stored as
        QString key;
        QString text;
        int column = 0;
        Qt::SortOrder firstOrder = Qt::AscendingOrder;
        int role = Qt::DisplayRole;
    };

    /// @param model the one of the view
    SortBar(QTreeView* view, QSortFilterProxyModel* model, const QList<Option>& options, QWidget* parent = nullptr);

    QString state() const;
    /// The first option is used if there is not one for it
    void restoreState(const QString& state);

   signals:
    /// By the user
    void changed();

   private:
    void choose(int number, Qt::SortOrder order);

    QTreeView* m_view;
    QSortFilterProxyModel* m_model;
    QList<Option> m_options;
    QList<QToolButton*> m_buttons;
    int m_current = 0;
    Qt::SortOrder m_order = Qt::AscendingOrder;
};
