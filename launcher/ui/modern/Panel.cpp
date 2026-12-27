// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#include "Panel.h"

#include <QPaintEvent>
#include <QPainter>

void Panel::setColor(const QColor& color)
{
    m_color = color;
    update();
}

void Panel::paintEvent(QPaintEvent* event)
{
    QPainter(this).fillRect(event->rect(), m_color);
}

void Panel::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    emit resized();
}
