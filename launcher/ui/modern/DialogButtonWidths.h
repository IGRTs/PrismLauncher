// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#pragma once

#include <QObject>

/**
 * Keeps the buttons at the bottom of the dialogs as wide as their texts. Style sheets that set a minimum width allow a dialog to make them
 * narrower than that, which cuts the texts. Install it on the application.
 */
class DialogButtonWidths : public QObject {
    Q_OBJECT
   public:
    using QObject::QObject;

    bool eventFilter(QObject* watched, QEvent* event) override;
};
