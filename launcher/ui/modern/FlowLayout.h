// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#pragma once

#include <QLayout>

/// Places the widgets side by side. Without space for all of them the last ones are reduced to their minimum size, and only after that
/// there is more than one row.
class FlowLayout : public QLayout {
    Q_OBJECT
   public:
    explicit FlowLayout(int spacing, QWidget* parent = nullptr);
    ~FlowLayout() override;

    void insertWidget(int index, QWidget* widget);
    /// This widget and the ones after it are kept at the right while everything fits in a single row
    void setFirstTrailing(QWidget* widget);

    void addItem(QLayoutItem* item) override;
    int count() const override { return static_cast<int>(m_items.size()); }
    QLayoutItem* itemAt(int index) const override { return m_items.value(index); }
    QLayoutItem* takeAt(int index) override;
    Qt::Orientations expandingDirections() const override { return {}; }
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int width) const override { return arrange(QRect(0, 0, width, 0), false); }
    QSize sizeHint() const override;
    QSize minimumSize() const override;
    void setGeometry(const QRect& rect) override;

   private:
    /// Returns the height that is needed
    int arrange(const QRect& rect, bool apply) const;

    QList<QLayoutItem*> m_items;
    QWidget* m_firstTrailing = nullptr;
};
