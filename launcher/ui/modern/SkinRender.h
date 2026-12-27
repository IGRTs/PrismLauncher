// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#pragma once

#include <QImage>
#include <QPixmap>

namespace SkinRender {
/**
 * Draws a standing player, seen from slightly above and to the side.
 *
 * @param texture 64x64 skin
 * @param height of the player, in device independent pixels
 */
QPixmap player(const QImage& texture, bool slimArms, int height, qreal devicePixelRatio);
}  // namespace SkinRender
