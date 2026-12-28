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
#include <QIcon>
#include <QPixmap>
#include <QString>
#include <functional>

/// Line icons of the main window, tinted at paint time.
namespace Glyphs {
QPixmap pixmap(const QString& name, int size, const QColor& color, qreal devicePixelRatio);
/// @param color asked for each time that it is painted, as it depends on the theme
QIcon icon(const QString& name, std::function<QColor()> color);
/// For the ones that are only complementary. Some themes do not have a color for that which can be read.
QColor mutedColor();
}  // namespace Glyphs
