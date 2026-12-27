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
#include <QToolButton>
#include <QVariantAnimation>

/**
 * Button of the main window: a translucent rounded tile that shrinks a little while pressed and springs back.
 * Shows a line glyph (see Glyphs) or, without one, its own icon().
 */
class ModernButton : public QToolButton {
    Q_OBJECT
   public:
    enum class Shape { Tile, Hexagon };
    enum class Accent { None, Glyph, Fill };

    explicit ModernButton(const QString& glyph, QWidget* parent = nullptr);

    /// Follow an action: state, tooltip, menu and (unlike a plain QToolButton) visibility.
    void bindAction(QAction* action);

    void setGlyph(const QString& glyph);
    void setGlyphSize(int size);
    void setGlyphColor(const QColor& color);
    void setTileSize(QSize size);
    void setRadius(qreal radius);
    void setShape(Shape shape);
    /// Solid background instead of the translucent layer
    void setFillColor(const QColor& color);
    /// Follows the accent color, which can change, instead of the colors set here
    void setAccent(Accent accent);
    /// Nothing is painted behind the glyph until the mouse is over it
    void setFlat(bool flat);
    void setHoverColor(const QColor& color);
    /// Text inside of the tile, after the glyph
    void setLabel(const QString& label, const QColor& color);
    /// Text below the tile
    void setCaption(const QString& caption);
    void setShowsMenuArrow(bool shows);

    /// For buttons whose mouse events are handled by the window frame
    void setFrameHover(bool hover);
    void setFramePressed(bool pressed);

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override { return sizeHint(); }

   protected:
    void paintEvent(QPaintEvent* event) override;
    void changeEvent(QEvent* event) override;

   private:
    void animatePress(bool pressed);
    void updateFixedSize();
    QFont captionFont() const;
    QColor glyphColor() const;
    QColor fillColor() const;

    QString m_glyph;
    QString m_caption;
    QString m_label;
    QColor m_labelColor;
    QColor m_glyphColor;
    QColor m_fillColor;
    QColor m_hoverColor;
    QSize m_tileSize{ 42, 36 };
    int m_glyphSize = 18;
    qreal m_radius = 12;
    qreal m_scale = 1;
    Shape m_shape = Shape::Tile;
    Accent m_accent = Accent::None;
    bool m_flat = false;
    bool m_showsMenuArrow = false;
    bool m_frameHover = false;
    QVariantAnimation m_pressAnimation;
};
