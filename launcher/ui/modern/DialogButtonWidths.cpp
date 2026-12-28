// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#include "DialogButtonWidths.h"

#include <QAbstractButton>
#include <QDialogButtonBox>
#include <QEvent>

bool DialogButtonWidths::eventFilter(QObject* watched, QEvent* event)
{
    // the layout is requested again after a text changes
    if (event->type() != QEvent::Show && event->type() != QEvent::LayoutRequest) {
        return false;
    }
    if (const auto* box = qobject_cast<QDialogButtonBox*>(watched); box != nullptr) {
        for (auto* button : box->buttons()) {
            button->ensurePolished();
            if (const int width = button->sizeHint().width(); button->minimumWidth() != width) {
                button->setMinimumWidth(width);
            }
        }
    }
    return false;
}
