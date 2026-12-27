/* Copyright 2013-2021 MultiMC Contributors
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#pragma once

#include <QEvent>
#include <QGuiApplication>
#include <QHash>
#include <QListView>
#include <QScrollBar>
#include <QStyledItemDelegate>

#include "ui/modern/Glyphs.h"
#include "ui/modern/ModernStyle.h"

class BasePage;
const int pageIconSize = 24;
const int modernPageIconSize = 18;

/// Line icon of a page in the Modern theme, or a null icon if it does not have any
inline QIcon modernPageIcon(const QString& pageId)
{
    static const QHash<QString, QString> s_glyphs{
        { "accounts", "user" },
        { "apis", "cloud" },
        { "appearance-settings", "palette" },
        { "console", "terminal" },
        { "coremods", "blocks" },
        { "custom", "box" },
        { "datapacks", "database" },
        { "external-tools", "wrench" },
        { "gameoptions", "sliders" },
        { "import", "folder" },
        { "java-settings", "coffee" },
        { "language-settings", "languages" },
        { "launcher-logs", "file" },
        { "launcher-settings", "sliders" },
        { "logs", "file" },
        { "managed_pack", "box" },
        { "minecraft-settings", "box" },
        { "mods", "blocks" },
        { "nilmods", "blocks" },
        { "notes", "pencil" },
        { "proxy-settings", "shield" },
        { "resourcepacks", "image" },
        { "screenshots", "camera" },
        { "servers", "server" },
        { "settings", "sliders" },
        { "shaderpacks", "sun" },
        { "texturepacks", "image" },
        { "vanilla", "box" },
        { "version", "box" },
        { "worlds", "globe" },
    };
    const auto glyph = s_glyphs.constFind(pageId);
    if (glyph == s_glyphs.constEnd()) {
        return {};
    }
    const auto pixmap = Glyphs::pixmap(*glyph, modernPageIconSize, Qt::white, qGuiApp->devicePixelRatio());
    QIcon icon(pixmap);
    // otherwise the style tints it
    icon.addPixmap(pixmap, QIcon::Selected);
    return icon;
}

class PageViewDelegate : public QStyledItemDelegate {
   public:
    PageViewDelegate(QObject* parent) : QStyledItemDelegate(parent) {}
    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const
    {
        QSize size = QStyledItemDelegate::sizeHint(option, index);
        size.setHeight(qMax(size.height(), ModernStyle::isActive() ? 40 : 32));
        return size;
    }
};

class PageModel : public QAbstractListModel {
   public:
    PageModel(QObject* parent = 0) : QAbstractListModel(parent)
    {
        QPixmap empty(pageIconSize, pageIconSize);
        empty.fill(Qt::transparent);
        m_emptyIcon = QIcon(empty);
    }
    virtual ~PageModel() {}

    int rowCount(const QModelIndex& parent = QModelIndex()) const { return parent.isValid() ? 0 : m_pages.size(); }
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const
    {
        switch (role) {
            case Qt::DisplayRole:
                return m_pages.at(index.row())->displayName();
            case Qt::DecorationRole: {
                if (ModernStyle::isActive()) {
                    if (const QIcon modern = modernPageIcon(m_pages.at(index.row())->id()); !modern.isNull())
                        return modern;
                }
                QIcon icon = m_pages.at(index.row())->icon();
                if (icon.isNull())
                    icon = m_emptyIcon;
                // HACK: fixes icon stretching on windows. TODO: report Qt bug for this
                return QIcon(icon.pixmap(QSize(48, 48)));
            }
        }
        return QVariant();
    }

    void setPages(const QList<BasePage*>& pages)
    {
        beginResetModel();
        m_pages = pages;
        endResetModel();
    }
    const QList<BasePage*>& pages() const { return m_pages; }

    BasePage* findPageEntryById(QString id)
    {
        for (auto page : m_pages) {
            if (page->id() == id)
                return page;
        }
        return nullptr;
    }

    QList<BasePage*> m_pages;
    QIcon m_emptyIcon;
};

class PageView : public QListView {
   public:
    PageView(QWidget* parent = 0) : QListView(parent)
    {
        setSizePolicy(QSizePolicy::MinimumExpanding, QSizePolicy::Expanding);
        setItemDelegate(new PageViewDelegate(this));
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    }

    virtual QSize sizeHint() const
    {
        int width = sizeHintForColumn(0) + frameWidth() * 2 + 5;
        if (verticalScrollBar()->isVisible())
            width += verticalScrollBar()->width();
        return QSize(width, 100);
    }

    virtual bool eventFilter(QObject* obj, QEvent* event)
    {
        if (obj == verticalScrollBar() && (event->type() == QEvent::Show || event->type() == QEvent::Hide))
            updateGeometry();
        return QListView::eventFilter(obj, event);
    }
};
