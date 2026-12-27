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
#include <QImage>
#include <QWidget>

/// Region of a window with its own, possibly translucent, background.
class Panel : public QWidget {
    Q_OBJECT
   public:
    explicit Panel(QWidget* parent = nullptr) : QWidget(parent) {}

    void setColor(const QColor& color);
    /// Solid beside the contents, which are at this edge, and fading into the window backdrop at the opposite one and at the bottom
    void setFade(Qt::Edge solidEdge);
    /// The picture of that background, for what is not a panel but has to continue one
    static QImage renderFade(const QSize& logicalSize, qreal ratio, Qt::Edge solidEdge, bool alongBottom = true);

   signals:
    void resized();

   protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

   private:
    QColor m_color;
    Qt::Edges m_solidEdge;
    QImage m_fade;
    QSize m_fadeSize;
};
