// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#include "ModernButton.h"

#include <QAction>
#include <QEvent>
#include <QPainter>
#include <QPainterPath>
#include <QStyleOptionToolButton>
#include <QTextLayout>
#include <QtMath>

#include "Glyphs.h"
#include "ModernStyle.h"

namespace {
constexpr int s_captionGap = 5;
constexpr int s_captionLines = 2;

void drawHexagon(QPainter& painter, const QRectF& rect, const QColor& color)
{
    // the outline pen has round joins, which gives the hexagon its rounded corners
    constexpr qreal rounding = 18;
    const qreal radius = (rect.height() - rounding) / 2;
    QPolygonF polygon;
    for (int i = 0; i < 6; ++i) {
        const qreal angle = qDegreesToRadians(60.0 * i - 90);
        polygon << rect.center() + QPointF(qCos(angle), qSin(angle)) * radius;
    }
    painter.setBrush(color);
    painter.setPen(QPen(color, rounding, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.drawPolygon(polygon);
}
}  // namespace

ModernButton::ModernButton(const QString& glyph, QWidget* parent)
    : QToolButton(parent), m_glyph(glyph), m_glyphColor(ModernStyle::white(0.88))
{
    setAttribute(Qt::WA_Hover);
    setFocusPolicy(Qt::TabFocus);
    setCursor(Qt::ArrowCursor);
    updateFixedSize();

    connect(&m_pressAnimation, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
        m_scale = value.toReal();
        update();
    });
    connect(this, &QAbstractButton::pressed, this, [this] { animatePress(true); });
    connect(this, &QAbstractButton::released, this, [this] { animatePress(false); });
}

void ModernButton::bindAction(QAction* action)
{
    setDefaultAction(action);
    setVisible(action->isVisible());
    connect(action, &QAction::visibleChanged, this, [this, action] { setVisible(action->isVisible()); });
}

void ModernButton::setGlyph(const QString& glyph)
{
    m_glyph = glyph;
    update();
}

void ModernButton::setGlyphSize(int size)
{
    m_glyphSize = size;
    update();
}

void ModernButton::setGlyphColor(const QColor& color)
{
    m_glyphColor = color;
    update();
}

void ModernButton::setTileSize(QSize size)
{
    m_tileSize = size;
    updateFixedSize();
}

void ModernButton::setRadius(qreal radius)
{
    m_radius = radius;
    update();
}

void ModernButton::setShape(Shape shape)
{
    m_shape = shape;
    update();
}

void ModernButton::setFillColor(const QColor& color)
{
    m_fillColor = color;
    update();
}

void ModernButton::setAccent(Accent accent)
{
    m_accent = accent;
    update();
}

QColor ModernButton::glyphColor() const
{
    switch (m_accent) {
        case Accent::Glyph:
            return ModernStyle::accentLine();
        case Accent::Fill:
            return ModernStyle::onAccent();
        default:
            return m_glyphColor;
    }
}

QColor ModernButton::fillColor() const
{
    return m_accent == Accent::Fill ? ModernStyle::accent() : m_fillColor;
}

void ModernButton::setFlat(bool flat)
{
    m_flat = flat;
    update();
}

void ModernButton::setHoverColor(const QColor& color)
{
    m_hoverColor = color;
    update();
}

void ModernButton::setLabel(const QString& label, const QColor& color)
{
    m_label = label;
    m_labelColor = color;
    update();
}

void ModernButton::setCaption(const QString& caption)
{
    m_caption = caption;
    updateFixedSize();
}

void ModernButton::setShowsMenuArrow(bool shows)
{
    m_showsMenuArrow = shows;
    update();
}

void ModernButton::setFrameHover(bool hover)
{
    if (m_frameHover != hover) {
        m_frameHover = hover;
        update();
    }
}

void ModernButton::setFramePressed(bool pressed)
{
    animatePress(pressed);
}

QFont ModernButton::captionFont() const
{
    QFont result = font();
    result.setPointSizeF(8);  // 10.7 pixels
    return result;
}

void ModernButton::updateFixedSize()
{
    setFixedSize(sizeHint());
    update();
}

QSize ModernButton::sizeHint() const
{
    QSize size = m_tileSize;
    if (!m_caption.isEmpty()) {
        size.rheight() += s_captionGap + QFontMetrics(captionFont()).lineSpacing() * s_captionLines;
    }
    return size;
}

void ModernButton::changeEvent(QEvent* event)
{
    QToolButton::changeEvent(event);
    if (event->type() == QEvent::FontChange) {
        updateFixedSize();
    }
}

void ModernButton::animatePress(bool pressed)
{
    m_pressAnimation.stop();
    if (style()->styleHint(QStyle::SH_Widget_Animate, nullptr, this) == 0) {
        m_scale = 1;
        update();
        return;
    }
    m_pressAnimation.setStartValue(m_scale);
    m_pressAnimation.setEndValue(pressed ? ModernStyle::PressScale : 1.0);
    m_pressAnimation.setDuration(pressed ? ModernStyle::PressInMs : ModernStyle::PressOutMs);
    m_pressAnimation.setEasingCurve(pressed ? QEasingCurve::OutQuad : QEasingCurve::OutBack);
    m_pressAnimation.start();
}

void ModernButton::paintEvent([[maybe_unused]] QPaintEvent* event)
{
    QStyleOptionToolButton option;
    initStyleOption(&option);
    const bool hovered = isEnabled() && (underMouse() || m_frameHover);
    const bool active = isChecked() || isDown();
    const QColor fill = fillColor();
    const QColor glyph = glyphColor();

    QPainter painter(this);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    if (!isEnabled()) {
        painter.setOpacity(0.35);
    }

    const QRectF tile(QPointF((width() - m_tileSize.width()) / 2.0, 0), QSizeF(m_tileSize));
    painter.save();
    painter.translate(tile.center());
    painter.scale(m_scale, m_scale);
    painter.translate(-tile.center());

    // background
    if (m_shape == Shape::Hexagon) {
        drawHexagon(painter, tile, hovered ? fill.lighter(108) : fill);
    } else {
        QColor background;
        if (fill.isValid()) {
            background = hovered ? fill.lighter(108) : fill;
        } else if (hovered && m_hoverColor.isValid()) {
            background = m_hoverColor;
        } else if (isChecked()) {
            background = ModernStyle::white(ModernStyle::ToneActive);
        } else if (hovered || active) {
            background = ModernStyle::white(ModernStyle::ToneHover);
        } else {
            background = ModernStyle::white(m_flat ? 0 : ModernStyle::ToneRest);
        }
        painter.setPen(Qt::NoPen);
        painter.setBrush(background);
        painter.drawRoundedRect(tile, m_radius, m_radius);

        // an active tile has a colored outline
        if (isChecked()) {
            painter.setBrush(Qt::NoBrush);
            painter.setPen(QPen(ModernStyle::accentLine(), 2));
            painter.drawRoundedRect(tile.adjusted(1, 1, -1, -1), m_radius - 1, m_radius - 1);
        }
    }

    // glyph or icon, with the menu arrow beside it
    constexpr int arrowSize = 12;
    constexpr int arrowGap = 3;
    QRectF glyphRect(0, 0, m_glyphSize, m_glyphSize);
    glyphRect.moveCenter(tile.center());
    if (m_showsMenuArrow) {
        glyphRect.translate(-(arrowSize + arrowGap) / 2.0, 0);
        const QRectF arrowRect(glyphRect.right() + arrowGap, tile.center().y() - arrowSize / 2.0, arrowSize, arrowSize);
        painter.drawPixmap(arrowRect.topLeft(), Glyphs::pixmap("chevron", arrowSize, glyph, devicePixelRatioF()));
    }
    if (!m_label.isEmpty()) {
        QFont labelFont = font();
        labelFont.setWeight(QFont::DemiBold);
        painter.setFont(labelFont);
        painter.setPen(m_accent == Accent::Fill ? glyph : m_labelColor);
        const int gap = m_glyph.isEmpty() ? 0 : m_glyphSize + 7;
        const QString label = painter.fontMetrics().elidedText(m_label, Qt::ElideRight, m_tileSize.width() - gap - 16);
        const int labelWidth = painter.fontMetrics().horizontalAdvance(label);
        const qreal left = tile.center().x() - (gap + labelWidth) / 2.0;
        glyphRect.moveLeft(left);
        painter.drawText(QRectF(left + gap, tile.top(), labelWidth + 2, tile.height()), Qt::AlignLeft | Qt::AlignVCenter, label);
    }
    if (m_glyph.isEmpty() && !m_label.isEmpty()) {
        // only text
    } else if (m_glyph.isEmpty()) {
        icon().paint(&painter, glyphRect.toRect());
    } else {
        painter.drawPixmap(glyphRect.topLeft(), Glyphs::pixmap(m_glyph, m_glyphSize, glyph, devicePixelRatioF()));
    }

    if (option.state.testFlag(QStyle::State_HasFocus) && option.state.testFlag(QStyle::State_KeyboardFocusChange)) {
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(ModernStyle::white(0.8), 2));
        painter.drawRoundedRect(tile.adjusted(1, 1, -1, -1), m_radius - 1, m_radius - 1);
    }
    painter.restore();

    if (!m_caption.isEmpty()) {
        painter.setFont(captionFont());
        painter.setPen(ModernStyle::white(hovered ? 0.85 : 0.6));
        painter.drawText(QRectF(0, tile.bottom() + s_captionGap, width(), height() - tile.bottom() - s_captionGap),
                         Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap, m_caption);
    }
}
