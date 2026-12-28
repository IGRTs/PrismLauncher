// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#pragma once

#include <QFrame>
#include <QIcon>
#include <QList>
#include <QSplitter>
#include <optional>
#include <utility>

#include "modplatform/ModIndex.h"

class QLabel;
class QScrollArea;
class QVBoxLayout;

/// What is beside a list: more about what is selected in it, and what can be done with that
class DetailsPanel : public QFrame {
    Q_OBJECT
   public:
    struct Details {
        QIcon icon;
        /// Can have the color codes of the game
        QString title;
        QString subtitle;
        std::optional<ModPlatform::IndexedVersionType> versionType;
        /// Something to pay attention to
        QString notice;
        bool noticeIsWarning = false;
        /// Can have the color codes of the game
        QString description;
        /// Names and values, which are HTML. The ones without a value are not shown.
        QList<std::pair<QString, QString>> facts;
    };

    explicit DetailsPanel(QWidget* parent = nullptr);

    /// Shown with a single item, below its name
    void setActions(QWidget* actions);
    /// Shown with a single item, after what is told about it
    void setMoreActions(QWidget* actions);
    /// Shown with more than one item
    void setCommonActions(QWidget* actions);

    /// With nothing selected
    void showMessage(const QString& message);
    void showDetails(const Details& details);
    void showSeveral(const QString& title, const QList<std::pair<QIcon, QString>>& items);

    /// HTML that can be split in lines where the words of a file name end
    static QString breakable(const QString& text);

   private:
    void setBody(QWidget* body);
    void showActions(bool several);

    QLabel* m_message;
    QWidget* m_content;
    QLabel* m_icon;
    QLabel* m_title;
    QLabel* m_badge;
    QLabel* m_subtitle;
    QLabel* m_notice;
    QVBoxLayout* m_layout;
    QScrollArea* m_scroll;
    QVBoxLayout* m_scrollLayout;
    QWidget* m_body = nullptr;
    QFrame* m_line;
    QFrame* m_actionsLine;
    QWidget* m_actions = nullptr;
    QWidget* m_moreActions = nullptr;
    QWidget* m_commonActions = nullptr;
};

/// Has a list and its panel, whose width is the same in every page
class DetailsSplitter : public QSplitter {
    Q_OBJECT
   public:
    DetailsSplitter(QWidget* list, DetailsPanel* panel, QWidget* parent = nullptr);

   protected:
    void showEvent(QShowEvent* event) override;
    QSplitterHandle* createHandle() override;
};
