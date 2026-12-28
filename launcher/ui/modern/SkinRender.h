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
/// The same, but seen from behind and wearing a cape, whose texture may be null
QPixmap playerFromBehind(const QImage& texture, const QImage& cape, bool slimArms, int height, qreal devicePixelRatio);

/// The side of a cape that is seen when somebody wears it. Null if the texture is not from a cape.
QImage capeBack(const QImage& texture);
}  // namespace SkinRender
