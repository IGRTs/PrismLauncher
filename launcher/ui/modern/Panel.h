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
#include <QWidget>

/// Region of the main window with a single, possibly translucent, background color.
class Panel : public QWidget {
    Q_OBJECT
   public:
    explicit Panel(QWidget* parent = nullptr) : QWidget(parent) {}

    void setColor(const QColor& color);

   signals:
    void resized();

   protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

   private:
    QColor m_color;
};
