// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#pragma once

#include <QList>
#include <QPixmap>
#include <QPointer>
#include <QToolButton>

class QAction;

/// The active account. Expands upwards to show the other ones and their actions.
class AccountButton : public QToolButton {
    Q_OBJECT
   public:
    explicit AccountButton(QWidget* parent = nullptr);

    /// @param face may be null
    void setAccount(const QString& name, const QPixmap& face);
    /// What is shown when expanded. The actions of the accounts are checkable.
    void setActions(const QList<QAction*>& accounts, const QList<QAction*>& others);

    QSize sizeHint() const override;

   protected:
    void paintEvent(QPaintEvent* event) override;

   private:
    void expand();

    QPixmap m_face;
    QList<QPointer<QAction>> m_accounts;
    QList<QPointer<QAction>> m_others;
};
