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
#include <cmath>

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
constexpr int SkinPanelWidth = 232;
constexpr int PageListWidth = 250;

inline const QColor DefaultAccent{ 150, 219, 89 };
namespace Detail {
inline QColor currentAccent = DefaultAccent;

/// Relative luminance, as defined by WCAG
inline qreal luminance(const QColor& color)
{
    const auto linear = [](qreal value) { return value <= 0.04045 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4); };
    return 0.2126 * linear(color.redF()) + 0.7152 * linear(color.greenF()) + 0.0722 * linear(color.blueF());
}
}  // namespace Detail

/// Chosen in the appearance settings. The windows need to be painted again after it changes.
inline void setAccent(const QColor& color)
{
    Detail::currentAccent = color.isValid() ? color : DefaultAccent;
}
/// For the background of what stands out
inline QColor accent()
{
    return Detail::currentAccent;
}
/// Whether white is easy to read over the accent color
inline bool isAccentDark()
{
    return 1.05 / (Detail::luminance(accent()) + 0.05) >= 3;
}
/// For what is drawn over the accent color
inline QColor onAccent()
{
    if (isAccentDark()) {
        return Qt::white;
    }
    const QColor color = accent().toHsl();
    return QColor::fromHslF(qMax(color.hslHueF(), 0.0F), color.hslSaturationF(), 0.11F).toRgb();
}
/// For glyphs, outlines and links: the accent color, lighter if it would not be seen over the dark contents
inline QColor accentLine()
{
    QColor color = accent().toHsl();
    float lightness = color.lightnessF();
    while (lightness < 1 && (Detail::luminance(color) + 0.05) / 0.074 < 3) {
        lightness = qMin(lightness + 0.02F, 1.0F);
        color = QColor::fromHslF(qMax(color.hslHueF(), 0.0F), color.hslSaturationF(), lightness);
    }
    return color.toRgb();
}

inline const QColor Danger{ 242, 112, 112 };
// something that is not in effect yet
inline const QColor Pending{ 240, 180, 90 };

// layer painted over the blurred backdrop, which is only seen through the side panels
constexpr qreal ShadeSide = 0.32;
// in the main window the side panels go from this layer, at the edges, to the color of the contents
constexpr qreal ShadeEdge = 0.56;
inline const QColor FadeEdge{ 24, 24, 24 };

// the contents, and the side panels where the backdrop is not available
inline const QColor SolidMain{ 32, 32, 32 };
inline const QColor SolidSide{ 25, 25, 25 };
// what opens over the contents
inline const QColor SolidPopup{ 43, 43, 43 };
}  // namespace ModernStyle
