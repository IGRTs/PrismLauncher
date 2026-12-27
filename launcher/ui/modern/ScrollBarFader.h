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
#include <QTimer>
#include <QVariantAnimation>

class QGraphicsOpacityEffect;
class QScrollBar;

/// Hides a scroll bar some time after it was last used. It keeps its place, and comes back when scrolling or with the mouse over it.
class ScrollBarFader : public QObject {
    Q_OBJECT
   public:
    /// Does nothing for the ones that have it already
    static void attach(QScrollBar* bar);

    bool eventFilter(QObject* watched, QEvent* event) override;

   private:
    explicit ScrollBarFader(QScrollBar* bar);

    void wake();
    void rest();
    void fadeTo(qreal opacity, int duration);

    QScrollBar* m_bar;
    QGraphicsOpacityEffect* m_effect;
    QTimer m_idle;
    QVariantAnimation m_fade;
};
