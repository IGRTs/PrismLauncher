// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#pragma once

#include <QAbstractButton>
#include <QColor>
#include <QFrame>

class ColorArea;
class HueStrip;
class QLineEdit;
class QPushButton;

/// Small circle filled with a color
class ColorDot : public QAbstractButton {
    Q_OBJECT
   public:
    explicit ColorDot(const QColor& color, QWidget* parent = nullptr);

    QColor color() const { return m_color; }
    /// Draws a ring around the color
    void setCurrent(bool current);

    QSize sizeHint() const override { return { 24, 24 }; }

   protected:
    void paintEvent(QPaintEvent* event) override;

   private:
    QColor m_color;
    bool m_current = false;
};

/// Popup to choose any color, with the mouse or by its hexadecimal code
class ColorPopup : public QFrame {
    Q_OBJECT
   public:
    explicit ColorPopup(const QColor& color, QWidget* parent);

    /// Opens below the widget, or above if there is not enough space. Deleted when it closes.
    void showBelow(const QWidget* widget);

   signals:
    void colorChosen(const QColor& color);

   protected:
    void paintEvent(QPaintEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

   private:
    QColor color() const;
    void setColor(const QColor& color);
    void updateCode();
    void updatePreview();
    void accept();

    ColorArea* m_area;
    HueStrip* m_hue;
    QWidget* m_preview;
    QLineEdit* m_code;
    QPushButton* m_applyButton;
};
