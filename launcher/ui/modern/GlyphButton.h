// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#pragma once

#include <QToolButton>

/// Button of the pages, with a line glyph (see Glyphs) in the colors of the theme
class GlyphButton : public QToolButton {
    Q_OBJECT
   public:
    enum class Kind { Normal, Primary, Danger };

    explicit GlyphButton(const QString& glyph, Kind kind = Kind::Normal, QWidget* parent = nullptr);

    /// Follows the action, with its own text or a shorter one
    void bindAction(QAction* action, const QString& text = {});
    /// As above, showing only the glyph
    void bindIconAction(QAction* action);

    void setGlyph(const QString& glyph);
    void setGlyphText(const QString& text);
    /// Instead of the one of the action
    void setShortText(const QString& text);
    /// For the ones that are wider than their content
    void setCentered(bool centered) { m_centered = centered; }

    /// Allows it to have only the glyph when there is not enough space
    void setReducible(bool reducible);

    QSize minimumSizeHint() const override;

   protected:
    void paintEvent(QPaintEvent* event) override;

   private:
    void follow(QAction* action);

    Kind m_kind;
    bool m_centered = false;
    bool m_reducible = false;
    QString m_shortText;
};
