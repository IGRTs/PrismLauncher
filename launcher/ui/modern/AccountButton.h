// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#pragma once

#include <QPixmap>
#include <QToolButton>

/// The active account: the front of its skin standing on a tile, with the name below. Opens the accounts menu.
class AccountButton : public QToolButton {
    Q_OBJECT
   public:
    explicit AccountButton(QWidget* parent = nullptr);

    /// @param skinTexture PNG data of the Minecraft skin; may be empty
    void setAccount(const QString& name, const QByteArray& skinTexture, bool slimArms);

    QSize sizeHint() const override;

   protected:
    void paintEvent(QPaintEvent* event) override;

   private:
    QFont nameFont() const;

    QPixmap m_bust;
};
