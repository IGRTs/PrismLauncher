// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#include "GlyphButton.h"

#include <QAction>
#include <QApplication>
#include <QPalette>
#include <QStyleOptionToolButton>
#include <QStylePainter>

#include "Glyphs.h"
#include "ModernStyle.h"

GlyphButton::GlyphButton(const QString& glyph, Kind kind, QWidget* parent) : QToolButton(parent), m_kind(kind)
{
    setFocusPolicy(Qt::TabFocus);
    setIconSize({ 16, 16 });
    setProperty("primary", kind == Kind::Primary);
    setGlyph(glyph);
}

void GlyphButton::setGlyph(const QString& glyph)
{
    setIcon(Glyphs::icon(glyph, [kind = m_kind] {
        if (kind == Kind::Danger) {
            return ModernStyle::Danger;
        }
        if (kind == Kind::Primary && ModernStyle::isActive()) {
            return ModernStyle::onAccent();
        }
        return QApplication::palette().color(QPalette::ButtonText);
    }));
}

void GlyphButton::setGlyphText(const QString& text)
{
    setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    // the style leaves almost no space after the icon
    setText(QLatin1Char(' ') + text);
}

void GlyphButton::bindAction(QAction* action, const QString& text)
{
    m_shortText = text;
    const auto update = [this, action] { setGlyphText(m_shortText.isEmpty() ? action->text().remove(QLatin1Char('&')) : m_shortText); };
    connect(action, &QAction::changed, this, update);
    update();
    follow(action);
}

void GlyphButton::setShortText(const QString& text)
{
    m_shortText = text;
    setGlyphText(text);
}

void GlyphButton::setReducible(bool reducible)
{
    m_reducible = reducible;
    setSizePolicy(reducible ? QSizePolicy::Preferred : QSizePolicy::Fixed, QSizePolicy::Fixed);
}

QSize GlyphButton::minimumSizeHint() const
{
    const QSize hint = sizeHint();
    return m_reducible ? QSize(qMin(hint.height(), hint.width()), hint.height()) : hint;
}

void GlyphButton::paintEvent(QPaintEvent* event)
{
    const bool reduced = m_reducible && width() < sizeHint().width();
    if (!m_centered && !reduced) {
        QToolButton::paintEvent(event);
        return;
    }
    QStylePainter painter(this);
    QStyleOptionToolButton option;
    initStyleOption(&option);
    option.text.clear();
    option.icon = {};
    painter.drawComplexControl(QStyle::CC_ToolButton, option);

    QColor color = m_kind == Kind::Primary && ModernStyle::isActive() ? ModernStyle::onAccent() : palette().color(QPalette::ButtonText);
    if (!isEnabled()) {
        color.setAlphaF(0.35F);
    }
    constexpr int spacing = 8;
    if (reduced) {
        const QRect centered = QStyle::alignedRect(layoutDirection(), Qt::AlignCenter, iconSize(), rect());
        icon().paint(&painter, centered, Qt::AlignCenter, isEnabled() ? QIcon::Normal : QIcon::Disabled);
        return;
    }
    const QString label = text().trimmed();
    const int textWidth = fontMetrics().horizontalAdvance(label);
    const int left = qMax((width() - iconSize().width() - spacing - textWidth) / 2, 8);
    const QRect iconRect(QPoint(left, (height() - iconSize().height()) / 2), iconSize());
    icon().paint(&painter, iconRect, Qt::AlignCenter, isEnabled() ? QIcon::Normal : QIcon::Disabled);
    painter.setPen(color);
    const int textLeft = iconRect.right() + 1 + spacing;
    const int available = width() - textLeft - 4;
    painter.drawText(QRect(textLeft, 0, available, height()), Qt::AlignVCenter | Qt::AlignLeft,
                     fontMetrics().elidedText(label, Qt::ElideRight, available));
}

void GlyphButton::bindIconAction(QAction* action)
{
    const auto update = [this, action] { setAccessibleName(action->text().remove(QLatin1Char('&'))); };
    connect(action, &QAction::changed, this, update);
    update();
    follow(action);
}

void GlyphButton::follow(QAction* action)
{
    const auto update = [this, action] {
        setEnabled(action->isEnabled());
        setToolTip(action->toolTip());
        // showing it before it has a parent would open a window
        if (isHidden() == action->isVisible() && (parentWidget() != nullptr || !action->isVisible())) {
            setVisible(action->isVisible());
        }
    };
    connect(action, &QAction::changed, this, update);
    connect(this, &QAbstractButton::clicked, action, &QAction::trigger);
    update();
}
