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
#include <cmath>

#include "ModernStyle.h"

namespace {
/// From 0 to 1 between two points, without corners
double smoothRange(double position, double start, double end)
{
    const double t = qBound(0.0, (position - start) / (end - start), 1.0);
    return t * t * (3 - 2 * t);
}

QImage renderFade(const QSize& size, bool solidLeft)
{
    // in parts of the width, from the contents to the edge of the window: where the backdrop starts to be seen
    constexpr double sideStart = 0.42;
    // it is also seen along the bottom, from the outer corner, and disappears before the contents
    constexpr double bottomHeight = 170;
    constexpr double bottomFull = 0.44;
    constexpr double bottomEnd = 0.96;
    // the same color as the contents beside them, so that there is no line between them
    const double inner = ModernStyle::SolidMain.red();
    const double outer = ModernStyle::FadeEdge.red();

    QImage result(size, QImage::Format_ARGB32_Premultiplied);
    for (int y = 0; y < size.height(); ++y) {
        const double fromBottom = (size.height() - y - 0.5) / bottomHeight;
        auto* line = reinterpret_cast<QRgb*>(result.scanLine(y));
        for (int x = 0; x < size.width(); ++x) {
            const double position = (x + 0.5) / size.width();
            const double fromContents = solidLeft ? position : 1 - position;
            const double side = 1 - smoothRange(fromContents, sideStart, 1);
            const double bottom = smoothRange(std::hypot(1 - fromContents, fromBottom), bottomFull, bottomEnd);
            const double cover = side * bottom;
            // a solid layer, where it covers, over a translucent one
            const double veil = (1 - cover) * ModernStyle::ShadeEdge;
            const double tone = inner + (outer - inner) * smoothRange(fromContents, 0, 0.8);
            const int color = qRound(tone * cover + outer * veil);
            line[x] = qRgba(color, color, color, qRound(255 * (cover + veil)));
        }
    }
    return result;
}
}  // namespace

void Panel::setColor(const QColor& color)
{
    m_color = color;
    m_solidEdge = {};
    m_fade = {};
    update();
}

void Panel::setFade(Qt::Edge solidEdge)
{
    m_solidEdge = solidEdge;
    m_fade = {};
    update();
}

void Panel::paintEvent(QPaintEvent* event)
{
    QPainter painter(this);
    if (m_solidEdge == Qt::Edges{}) {
        painter.fillRect(event->rect(), m_color);
        return;
    }
    if (m_fade.size() != size()) {
        m_fade = renderFade(size(), m_solidEdge.testFlag(Qt::LeftEdge));
    }
    painter.drawImage(0, 0, m_fade);
}

void Panel::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    emit resized();
}
