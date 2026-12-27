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
/// How much of a blurred range covers a point
double blurredRange(double position, double start, double end)
{
    // this is how a Gaussian blur of a sharp range looks like
    constexpr double blur = 48;
    const auto step = [](double distance) { return 0.5 * (1 + std::erf(distance / (blur * std::sqrt(2.0)))); };
    return step(position - start) * step(end - position);
}

QImage renderFade(const QSize& size, bool solidLeft)
{
    // the solid center goes beyond the edge shared with the contents, so that it does not fade there
    constexpr int beyond = 150;
    constexpr int outer = 50;
    constexpr int top = 58;
    constexpr int bottom = 54;
    const double left = solidLeft ? -beyond : outer;
    const double right = size.width() - (solidLeft ? outer : -beyond);

    QList<double> columns(size.width());
    for (int x = 0; x < size.width(); ++x) {
        columns[x] = blurredRange(x + 0.5, left, right);
    }

    QImage result(size, QImage::Format_ARGB32_Premultiplied);
    for (int y = 0; y < size.height(); ++y) {
        const double row = blurredRange(y + 0.5, top, size.height() - bottom);
        auto* line = reinterpret_cast<QRgb*>(result.scanLine(y));
        for (int x = 0; x < size.width(); ++x) {
            const double cover = row * columns[x];
            // the center over a layer of black
            const double alpha = cover + (1 - cover) * ModernStyle::ShadeEdge;
            const int tone = qRound(ModernStyle::SolidCenter.red() * cover);
            line[x] = qRgba(tone, tone, tone, qRound(255 * alpha));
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
