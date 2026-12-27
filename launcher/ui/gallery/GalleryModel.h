// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#pragma once

#include <QAbstractListModel>
#include <QCache>
#include <QDateTime>
#include <QFileSystemWatcher>
#include <QFutureWatcher>
#include <QHash>
#include <QPixmap>
#include <QSet>
#include <QSortFilterProxyModel>
#include <QThreadPool>
#include <QTimer>

struct GalleryShot {
    QString path;
    QString instanceId;
    QDateTime date;
    QDateTime modified;
    /// Instances can share the same folder; only one of them has it when all are shown
    bool repeated = false;

    bool operator==(const GalleryShot&) const = default;
};

/// The screenshots of every instance, from the newest to the oldest. Follows the changes to their folders.
class GalleryModel : public QAbstractListModel {
    Q_OBJECT
   public:
    enum Roles { PathRole = Qt::UserRole, InstanceIdRole, DateRole };

    explicit GalleryModel(QObject* parent = nullptr);
    ~GalleryModel() override;

    int rowCount(const QModelIndex& parent = {}) const override;
    /// Asking for the decoration loads the thumbnail in the background
    QVariant data(const QModelIndex& index, int role) const override;

    const QList<GalleryShot>& shots() const { return m_shots; }
    /// Whether the folders were already read once
    bool isReady() const { return m_ready; }
    void refresh();

   signals:
    void refreshed();

   private:
    void setShots(const QList<GalleryShot>& shots);
    void requestThumbnail(const QString& path);
    void startThumbnails();
    void thumbnailLoaded(const QString& path, const QImage& image);

    QList<GalleryShot> m_shots;
    bool m_ready = false;
    bool m_refreshAgain = false;
    QFutureWatcher<QList<GalleryShot>> m_scan;
    QFileSystemWatcher m_folders;
    QTimer m_refreshTimer;

    QCache<QString, QPixmap> m_thumbnails;
    QSet<QString> m_failed;
    QSet<QString> m_loading;
    /// The last ones are the first to be loaded, because they are the ones in view
    QStringList m_queue;
    QThreadPool m_threads;
};

class GalleryFilter : public QSortFilterProxyModel {
    Q_OBJECT
   public:
    using QSortFilterProxyModel::QSortFilterProxyModel;

    /// Empty for all of them
    void setInstance(const QString& id);
    const QString& instance() const { return m_instance; }
    /// Both are included, and an invalid date is no limit
    void setDates(QDate from, QDate to);

    /// The screenshots within the dates by instance, with the ones of all instances under an empty id
    QHash<QString, int> counts() const;

   protected:
    bool filterAcceptsRow(int row, const QModelIndex& parent) const override;

   private:
    bool acceptsDate(const GalleryShot& shot) const;

    QString m_instance;
    QDate m_from;
    QDate m_to;
};
