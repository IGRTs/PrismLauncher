// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#include "SortBar.h"

#include <QApplication>
#include <QPalette>
#include <QSortFilterProxyModel>
#include <QToolButton>
#include <QTreeView>

#include "FlowLayout.h"
#include "Glyphs.h"

SortBar::SortBar(QTreeView* view, QSortFilterProxyModel* model, const QList<Option>& options, QWidget* parent)
    : QWidget(parent), m_view(view), m_model(model), m_options(options)
{
    setAccessibleName(tr("Sort by"));
    auto* layout = new FlowLayout(1, this);
    for (int i = 0; i < m_options.size(); ++i) {
        auto* button = new QToolButton(this);
        button->setText(m_options.at(i).text);
        button->setToolTip(tr("Sort by: %1").arg(m_options.at(i).text));
        button->setCheckable(true);
        button->setFocusPolicy(Qt::TabFocus);
        button->setIconSize({ 12, 12 });
        // the arrow goes after the text
        button->setLayoutDirection(layoutDirection() == Qt::LeftToRight ? Qt::RightToLeft : Qt::LeftToRight);
        connect(button, &QToolButton::clicked, this, [this, i] {
            const bool again = i == m_current;
            choose(i, again ? (m_order == Qt::AscendingOrder ? Qt::DescendingOrder : Qt::AscendingOrder) : m_options.at(i).firstOrder);
            emit changed();
        });
        layout->addWidget(button);
        m_buttons.append(button);
    }
}

QString SortBar::state() const
{
    return m_options.at(m_current).key + (m_order == Qt::AscendingOrder ? QStringLiteral(" ^") : QStringLiteral(" v"));
}

void SortBar::restoreState(const QString& state)
{
    for (int i = 0; i < m_options.size(); ++i) {
        if (state == m_options.at(i).key + QStringLiteral(" ^")) {
            choose(i, Qt::AscendingOrder);
            return;
        }
        if (state == m_options.at(i).key + QStringLiteral(" v")) {
            choose(i, Qt::DescendingOrder);
            return;
        }
    }
    choose(0, m_options.first().firstOrder);
}

void SortBar::choose(int number, Qt::SortOrder order)
{
    m_current = number;
    m_order = order;
    m_model->setSortRole(m_options.at(number).role);
    m_view->sortByColumn(m_options.at(number).column, order);

    for (int i = 0; i < m_buttons.size(); ++i) {
        auto* button = m_buttons.at(i);
        const bool current = i == number;
        button->setChecked(current);
        button->setToolButtonStyle(current ? Qt::ToolButtonTextBesideIcon : Qt::ToolButtonTextOnly);
        button->setIcon(current ? Glyphs::icon(order == Qt::AscendingOrder ? QStringLiteral("arrow-up") : QStringLiteral("arrow-down"),
                                               [] { return QApplication::palette().color(QPalette::ButtonText); })
                                : QIcon());
    }
}
