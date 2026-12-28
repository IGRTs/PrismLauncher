// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#include "FlowLayout.h"

#include <QHash>
#include <QStyle>
#include <QWidget>

FlowLayout::FlowLayout(int spacing, QWidget* parent) : QLayout(parent)
{
    setContentsMargins(0, 0, 0, 0);
    setSpacing(spacing);
}

FlowLayout::~FlowLayout()
{
    qDeleteAll(m_items);
}

void FlowLayout::addItem(QLayoutItem* item)
{
    m_items.append(item);
    invalidate();
}

void FlowLayout::insertWidget(int index, QWidget* widget)
{
    addChildWidget(widget);
    m_items.insert(index, new QWidgetItem(widget));
    invalidate();
}

void FlowLayout::setFirstTrailing(QWidget* widget)
{
    m_firstTrailing = widget;
    invalidate();
}

QLayoutItem* FlowLayout::takeAt(int index)
{
    if (index < 0 || index >= m_items.size()) {
        return nullptr;
    }
    invalidate();
    return m_items.takeAt(index);
}

QSize FlowLayout::sizeHint() const
{
    QSize result(0, 0);
    for (const auto* item : m_items) {
        if (!item->isEmpty()) {
            const QSize size = item->sizeHint();
            result = { result.width() + size.width() + (result.isEmpty() ? 0 : spacing()), qMax(result.height(), size.height()) };
        }
    }
    return result;
}

QSize FlowLayout::minimumSize() const
{
    QSize result(0, 0);
    for (const auto* item : m_items) {
        if (!item->isEmpty()) {
            result = result.expandedTo(item->minimumSize());
        }
    }
    return result;
}

void FlowLayout::setGeometry(const QRect& rect)
{
    QLayout::setGeometry(rect);
    arrange(rect, true);
}

int FlowLayout::arrange(const QRect& rect, bool apply) const
{
    int slack = rect.width() - sizeHint().width();
    QHash<const QLayoutItem*, int> reduced;
    for (int i = count() - 1; i >= 0 && slack < 0; --i) {
        const auto* item = m_items.at(i);
        const int difference = item->isEmpty() ? 0 : item->sizeHint().width() - item->minimumSize().width();
        if (difference > 0) {
            reduced.insert(item, item->minimumSize().width());
            slack += difference;
        }
    }

    int x = 0;
    int y = 0;
    int rowHeight = 0;
    for (auto* item : m_items) {
        if (item->isEmpty()) {
            continue;
        }
        const QSize size(reduced.value(item, item->sizeHint().width()), item->sizeHint().height());
        if (x > 0 && x + size.width() > rect.width()) {
            x = 0;
            y += rowHeight + spacing();
            rowHeight = 0;
        }
        if (slack > 0 && m_firstTrailing != nullptr && item->widget() == m_firstTrailing) {
            x += slack;
        }
        if (apply) {
            item->setGeometry(QStyle::visualRect(parentWidget()->layoutDirection(), rect, QRect(rect.topLeft() + QPoint(x, y), size)));
        }
        x += size.width() + spacing();
        rowHeight = qMax(rowHeight, size.height());
    }
    return y + rowHeight;
}
