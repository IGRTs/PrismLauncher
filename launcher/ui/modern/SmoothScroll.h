// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#pragma once

#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QPointer>
#include <QScrollBar>
#include <QTimer>

/**
 * Makes the mouse wheel glide to its destination, instead of jumping there, in everything that scrolls.
 * Install it on the application. Touchpads, the keyboard and dragging the scroll bars already move little by little, and are left alone.
 */
class SmoothScroll : public QObject {
    Q_OBJECT
   public:
    explicit SmoothScroll(QObject* parent = nullptr);

    bool eventFilter(QObject* watched, QEvent* event) override;

   private:
    struct Motion {
        QPointer<QScrollBar> bar;
        double position;
        double target;
        /// To notice when something else moves the scroll bar
        int lastValue;
    };

    void advance();

    QHash<QScrollBar*, Motion> m_motions;
    QTimer m_frames;
    QElapsedTimer m_clock;
};
