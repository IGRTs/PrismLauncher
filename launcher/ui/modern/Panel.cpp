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

/// Round up or down so that, among the neighbouring pixels, the average is the exact value. The fade goes through very few tones,
/// and each one would be seen as a wide band otherwise.
int dithered(double value, int x, int y)
{
    // interleaved gradient noise, by Jorge Jimenez
    const double pattern = 0.06711056 * x + 0.00583715 * y;
    const double noise = 52.9829189 * (pattern - std::floor(pattern));
    return qBound(0, static_cast<int>(std::floor(value + noise - std::floor(noise))), 255);
}
}  // namespace

QImage Panel::renderFade(const QSize& logicalSize, qreal ratio, Qt::Edge solidEdge, bool alongBottom)
{
    const bool solidLeft = solidEdge == Qt::LeftEdge;
    // in parts of the width, from the contents to the edge of the window: where the backdrop starts to be seen
    constexpr double sideStart = 0.42;
    // it is also seen along the bottom, from the outer corner, and disappears before the contents
    constexpr double bottomHeight = 170;
    constexpr double bottomFull = 0.44;
    constexpr double bottomEnd = 0.96;
    // the same color as the contents beside them, so that there is no line between them
    const double inner = ModernStyle::SolidMain.red();
    const double outer = ModernStyle::FadeEdge.red();

    // with the pixels of the screen, or the dithering would be scaled
    const QSize size = (QSizeF(logicalSize) * ratio).toSize();
    struct Column {
        double fromEdge;
        double side;
        double tone;
    };
    QList<Column> columns(size.width());
    for (int x = 0; x < size.width(); ++x) {
        const double position = (x + 0.5) / size.width();
        const double fromContents = solidLeft ? position : 1 - position;
        columns[x] = { 1 - fromContents, 1 - smoothRange(fromContents, sideStart, 1),
                       inner + (outer - inner) * smoothRange(fromContents, 0, 0.8) };
    }

    QImage result(size, QImage::Format_ARGB32_Premultiplied);
    result.setDevicePixelRatio(ratio);
    for (int y = 0; y < size.height(); ++y) {
        const double fromBottom = (size.height() - y - 0.5) / (bottomHeight * ratio);
        auto* line = reinterpret_cast<QRgb*>(result.scanLine(y));
        for (int x = 0; x < size.width(); ++x) {
            const auto& column = columns[x];
            const double bottom =
                alongBottom && fromBottom < bottomEnd ? smoothRange(std::hypot(column.fromEdge, fromBottom), bottomFull, bottomEnd) : 1;
            const double cover = column.side * bottom;
            // a solid layer, where it covers, over a translucent one
            const double veil = (1 - cover) * ModernStyle::ShadeEdge;
            const int color = dithered(column.tone * cover + outer * veil, x, y);
            // another part of the pattern, so that both do not change at the same pixels
            const int alpha = dithered(255 * (cover + veil), x + 47, y + 17);
            line[x] = qRgba(color, color, color, alpha);
        }
    }
    return result;
}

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
    const qreal ratio = devicePixelRatioF();
    if (m_fade.isNull() || m_fadeSize != size() || !qFuzzyCompare(m_fade.devicePixelRatio(), ratio)) {
        m_fadeSize = size();
        m_fade = renderFade(m_fadeSize, ratio, m_solidEdge.testFlag(Qt::LeftEdge) ? Qt::LeftEdge : Qt::RightEdge);
    }
    painter.drawImage(0, 0, m_fade);
}

void Panel::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    emit resized();
}
