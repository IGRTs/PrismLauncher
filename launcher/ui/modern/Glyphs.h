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
#include <QPixmap>
#include <QString>

/// Line icons of the main window, tinted at paint time.
namespace Glyphs {
QPixmap pixmap(const QString& name, int size, const QColor& color, qreal devicePixelRatio);
}
