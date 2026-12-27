// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#pragma once

#include <QColor>
#include <QCoreApplication>
#include <QVariant>

/// Visual constants shared by the custom widgets. Tones are light white layers over the window backdrop.
namespace ModernStyle {
inline constexpr const char* ThemeProperty = "modernTheme";
/// Whether the Modern theme is the current one. The main window looks the same in every theme, the other windows do not.
inline bool isActive()
{
    return QCoreApplication::instance()->property(ThemeProperty).toBool();
}

inline QColor white(qreal alpha)
{
    return QColor::fromRgbF(1.0F, 1.0F, 1.0F, static_cast<float>(alpha));
}
inline QColor black(qreal alpha)
{
    return QColor::fromRgbF(0.0F, 0.0F, 0.0F, static_cast<float>(alpha));
}

// layer strength of a tile (0 = nothing, 1 = solid white)
constexpr qreal ToneRest = 0.06;
constexpr qreal ToneHover = 0.10;
constexpr qreal ToneActive = 0.18;

// how much a control shrinks while pressed, and how long it takes to spring back
constexpr qreal PressScale = 0.93;
constexpr int PressInMs = 80;
constexpr int PressOutMs = 220;

constexpr int HeaderHeight = 56;
constexpr int SidePanelWidth = 284;
constexpr int PageListWidth = 250;

inline const QColor Accent{ 150, 219, 89 };
inline const QColor OnAccent{ 24, 48, 8 };
inline const QColor Danger{ 242, 112, 112 };

// layers painted over the blurred backdrop; the content is darker than the side panel
constexpr qreal ShadeSide = 0.32;
constexpr qreal ShadeMain = 0.46;

// used where the backdrop is not available
inline const QColor SolidMain{ 32, 32, 32 };
inline const QColor SolidSide{ 25, 25, 25 };
}  // namespace ModernStyle
