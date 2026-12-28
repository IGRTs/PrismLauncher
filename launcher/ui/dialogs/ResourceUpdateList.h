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
#include <QTreeWidget>

#include "ResourceDownloadTask.h"
#include "modplatform/CheckUpdateTask.h"
#include "net/NetJob.h"

class QCheckBox;

/// The updates that were found, with everything about each one in a single line
class ResourceUpdateList : public QTreeWidget {
    Q_OBJECT
   public:
    struct Entry {
        CheckUpdateTask::Update update;
        /// Names of the resources that need this one, if it was not installed
        QStringList requiredBy;
        QPixmap icon;
        bool hasProjectIcon = false;
    };

    explicit ResourceUpdateList(QWidget* parent = nullptr);
    ~ResourceUpdateList() override;

    /// @param installed the resource that is going to be replaced. May be null.
    void append(const CheckUpdateTask::Update& update, const QStringList& requiredBy, Resource* installed);
    /// Call it after adding everything: sorts the list and downloads the icons of the projects
    void finish();

    bool isEmpty() const { return m_entries.isEmpty(); }
    int count() const { return static_cast<int>(m_entries.size()); }
    int checkedCount() const;
    bool hasDependencies() const;
    void toggleDependencies();
    QList<ResourceDownloadTask::Ptr> checkedTasks() const;

    const Entry& entry(int number) const { return m_entries.at(number); }
    /// Marks whose changelog is being shown, or none with -1
    void setViewed(int number);

   signals:
    void checkedChanged();
    /// The changelog of an entry was asked for or, with -1, is not wanted anymore
    void viewRequested(int number);

   protected:
    void drawRow(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    void resizeEvent(QResizeEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override { mousePressEvent(event); }
    void keyPressEvent(QKeyEvent* event) override;
    bool viewportEvent(QEvent* event) override;

   private:
    enum Column { ProjectColumn, OldVersionColumn, NewVersionColumn, ChangelogColumn, ColumnCount };

    int entryOf(const QTreeWidgetItem* item) const;
    QRect buttonRect(const QRect& cell) const;
    bool isOverButton(const QPoint& position) const;
    void setChecked(const QList<QTreeWidgetItem*>& items, bool checked);
    void updateColumns();
    void updateCheckAll();
    void loadIcons(ModPlatform::ResourceProvider provider);
    void downloadIcons(ModPlatform::ResourceProvider provider, const QHash<QString, QString>& addresses);
    void setIcon(int number, const QPixmap& icon, bool fromProject);

    void paintProject(QPainter& painter, const QRect& cell, const Entry& entry, Qt::CheckState state) const;
    void paintNewVersion(QPainter& painter, const QRect& cell, const Entry& entry) const;
    void paintButton(QPainter& painter, const QRect& cell, bool hovered, bool viewed) const;

    QList<Entry> m_entries;
    QList<Task::Ptr> m_jobs;
    QCheckBox* m_checkAll;
    QPoint m_mouse{ -1, -1 };
    int m_viewed = -1;
};
