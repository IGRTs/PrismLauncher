// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#pragma once

#include <QString>

#include "minecraft/auth/MinecraftAccount.h"

class QWidget;
class SkinList;

/// What can be done with skins from more than one place of the interface. These show their own progress and error messages.
namespace SkinActions {
/// Uses a skin and a cape, which may be empty, in an account
bool upload(QWidget* parent, const MinecraftAccountPtr& account, const QString& path, const QString& variant, const QString& capeId);

/// These return the name of the new skin, or an empty string if it could not be added
QString addFromUrl(QWidget* parent, SkinList& skins, const QString& address);
QString addFromPlayer(QWidget* parent, SkinList& skins, const MinecraftAccountPtr& account, const QString& player);
}  // namespace SkinActions
