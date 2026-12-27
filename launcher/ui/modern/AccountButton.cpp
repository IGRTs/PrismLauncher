// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#include "AccountButton.h"

#include <QPainter>
#include <QPainterPath>
#include <QtMath>

#include "Glyphs.h"
#include "ModernStyle.h"

namespace {
constexpr int s_pillHeight = 28;
constexpr int s_tileSize = 64;
// the head sticks out of the tile
constexpr int s_headroom = 16;
constexpr int s_arrowSize = 12;
constexpr int s_maxNameWidth = 150;
constexpr int s_pixel = 4;

/// Draws head, torso and arms as seen from the front, one image pixel per texture pixel
QPixmap renderBust(const QByteArray& data, bool slimArms)
{
    QImage texture;
    if (!texture.loadFromData(data, "PNG") || texture.width() != 64) {
        return {};
    }
    const bool modernLayout = texture.height() == 64;
    const int arm = slimArms ? 3 : 4;

    QImage bust(16, 20, QImage::Format_ARGB32_Premultiplied);
    bust.fill(Qt::transparent);
    QPainter painter(&bust);
    auto part = [&](int x, int y, int u, int v, int w, int h) { painter.drawImage(QPoint(x, y), texture, QRect(u, v, w, h)); };

    part(4, 8, 20, 20, 8, 12);          // torso
    part(4 - arm, 8, 44, 20, arm, 12);  // right arm
    if (modernLayout) {
        part(12, 8, 36, 52, arm, 12);  // left arm
        // outer layers
        part(4, 8, 20, 36, 8, 12);
        part(4 - arm, 8, 44, 36, arm, 12);
        part(12, 8, 52, 52, arm, 12);
    } else {
        // old skins reuse the right arm, mirrored
        painter.drawImage(QPoint(12, 8), texture.copy(44, 20, arm, 12).flipped(Qt::Horizontal));
    }
    part(4, 0, 8, 8, 8, 8);   // head
    part(4, 0, 40, 8, 8, 8);  // hat
    painter.end();
    return QPixmap::fromImage(bust);
}
}  // namespace

AccountButton::AccountButton(QWidget* parent) : QToolButton(parent)
{
    setAttribute(Qt::WA_Hover);
    setFocusPolicy(Qt::TabFocus);
    setPopupMode(QToolButton::InstantPopup);
}

void AccountButton::setAccount(const QString& name, const QByteArray& skinTexture, bool slimArms)
{
    setText(name);
    m_bust = renderBust(skinTexture, slimArms);
    resize(sizeHint());
    updateGeometry();
    update();
}

QFont AccountButton::nameFont() const
{
    QFont result = font();
    result.setPointSizeF(9.375);  // 12.5 pixels
    result.setWeight(QFont::DemiBold);
    return result;
}

QSize AccountButton::sizeHint() const
{
    const int nameWidth = qMin(QFontMetrics(nameFont()).horizontalAdvance(text()) + 2, s_maxNameWidth);
    return { qMax(s_tileSize, nameWidth + s_arrowSize + 28), s_headroom + s_tileSize + 4 + s_pillHeight };
}

void AccountButton::paintEvent([[maybe_unused]] QPaintEvent* event)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const qreal tone = underMouse() || isDown() ? ModernStyle::ToneActive : ModernStyle::ToneHover;

    // tile
    const QRect tile((width() - s_tileSize) / 2, s_headroom, s_tileSize, s_tileSize);
    painter.setPen(Qt::NoPen);
    painter.setBrush(ModernStyle::white(tone));
    painter.drawRoundedRect(tile, 18, 18);

    if (m_bust.isNull()) {
        icon().paint(&painter, tile.adjusted(14, 14, -14, -14));
    } else {
        // cut by the rounded bottom of the tile, free above it
        QPainterPath clip;
        clip.addRoundedRect(tile, 18, 18);
        QPainterPath above;
        above.addRect(0, 0, width(), tile.center().y());
        painter.save();
        painter.setClipPath(clip.united(above));
        painter.setRenderHint(QPainter::SmoothPixmapTransform, false);
        painter.drawPixmap(QRect(tile.center().x() + 1 - 8 * s_pixel, 2, 16 * s_pixel, 20 * s_pixel), m_bust);
        painter.restore();
    }

    // name
    const QRectF pill(0, height() - s_pillHeight, width(), s_pillHeight);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(46, 46, 46, 235));
    painter.drawRoundedRect(pill, 12, 12);
    painter.setBrush(ModernStyle::white(underMouse() ? ModernStyle::ToneHover : ModernStyle::ToneRest));
    painter.drawRoundedRect(pill, 12, 12);

    painter.setFont(nameFont());
    painter.setPen(ModernStyle::white(0.92));
    const QRectF textRect = pill.adjusted(12, 0, -12 - s_arrowSize - 2, 0);
    painter.drawText(textRect, Qt::AlignCenter, painter.fontMetrics().elidedText(text(), Qt::ElideRight, qCeil(textRect.width())));
    painter.drawPixmap(QPointF(pill.right() - 10 - s_arrowSize, pill.center().y() - s_arrowSize / 2.0),
                       Glyphs::pixmap("chevron", s_arrowSize, ModernStyle::white(0.6), devicePixelRatioF()));

    if (hasFocus() && focusPolicy() != Qt::NoFocus && window()->testAttribute(Qt::WA_KeyboardFocusChange)) {
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(ModernStyle::white(0.8), 2));
        painter.drawRoundedRect(pill.adjusted(1, 1, -1, -1), 11, 11);
    }
}
