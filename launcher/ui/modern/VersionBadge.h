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
#include <QRectF>

#include "modplatform/ModIndex.h"

class QFont;
class QPainter;

/// The letter of a release, a beta or an alpha version, inside of a circle
namespace VersionBadge {
constexpr int Size = 22;

QColor color(const ModPlatform::IndexedVersionType& type);
void paint(QPainter& painter, const QRectF& circle, const ModPlatform::IndexedVersionType& type, const QFont& font);
}  // namespace VersionBadge
