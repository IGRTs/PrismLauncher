// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#include "VersionBadge.h"

#include <QFont>
#include <QPainter>

#include "ModernStyle.h"

namespace {
QColor typeColor(const ModPlatform::IndexedVersionType& type)
{
    switch (type.value()) {
        case ModPlatform::IndexedVersionType::Release:
            return { 74, 200, 120 };
        case ModPlatform::IndexedVersionType::Beta:
            return { 240, 160, 80 };
        case ModPlatform::IndexedVersionType::Alpha:
            return ModernStyle::Danger;
        default:
            return { 150, 150, 150 };
    }
}
}  // namespace

void VersionBadge::paint(QPainter& painter, const QRectF& circle, const ModPlatform::IndexedVersionType& type, const QFont& font)
{
    const QColor color = typeColor(type);
    QColor background = color;
    background.setAlphaF(0.2F);
    painter.setPen(Qt::NoPen);
    painter.setBrush(background);
    painter.drawEllipse(circle);

    QFont letter = font;
    letter.setWeight(QFont::Bold);
    letter.setPointSizeF(letter.pointSizeF() * 0.88);
    painter.setFont(letter);
    painter.setPen(color);
    painter.drawText(circle, Qt::AlignCenter, type.toString().left(1));
}
