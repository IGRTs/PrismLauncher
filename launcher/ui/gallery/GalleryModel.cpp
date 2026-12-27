// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#include "GalleryModel.h"

#include <QDir>
#include <QImageReader>
#include <QRegularExpression>
#include <QtConcurrentRun>
#include <algorithm>
#include <utility>

#include "Application.h"
#include "FileSystem.h"
#include "InstanceList.h"
#include "minecraft/MinecraftInstance.h"

namespace {
constexpr QSize s_thumbnailSize(480, 270);
constexpr int s_cacheKilobytes = 160 * 1024;
constexpr int s_threads = 4;
constexpr int s_queueLimit = 80;

struct Folder {
    QString instanceId;
    QString path;
};

QDateTime shotDate(const QFileInfo& file)
{
    // The game puts the date in the name, which survives copying the files
    static const QRegularExpression s_name(R"(^(\d{4}-\d{2}-\d{2}_\d{2}\.\d{2}\.\d{2}))");
    const auto match = s_name.match(file.fileName());
    if (match.hasMatch()) {
        const auto date = QDateTime::fromString(match.captured(1), QStringLiteral("yyyy-MM-dd_HH.mm.ss"));
        if (date.isValid()) {
            return date;
        }
    }
    return file.lastModified();
}

QList<GalleryShot> readFolders(const QList<Folder>& folders)
{
    QList<GalleryShot> result;
    QSet<QString> known;
    for (const auto& folder : folders) {
        const QDir dir(folder.path);
        const QString canonical = dir.canonicalPath();
        const bool repeated = known.contains(canonical);
        known.insert(canonical);
        const auto files = dir.entryInfoList({ "*.png", "*.jpg", "*.jpeg" }, QDir::Files);
        for (const auto& file : files) {
            result.append({ file.absoluteFilePath(), folder.instanceId, shotDate(file), file.lastModified(), repeated });
        }
    }
    std::ranges::sort(result,
                      [](const GalleryShot& a, const GalleryShot& b) { return a.date != b.date ? a.date > b.date : a.path < b.path; });
    return result;
}

QImage loadThumbnail(const QString& path)
{
    QImageReader reader(path);
    // the contents are what matters, not the extension
    reader.setDecideFormatFromContent(true);
    const QImage image = reader.read();
    if (image.isNull()) {
        return {};
    }
    const QImage scaled = image.scaled(s_thumbnailSize, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    const QPoint corner((scaled.width() - s_thumbnailSize.width()) / 2, (scaled.height() - s_thumbnailSize.height()) / 2);
    // the transparency of some screenshots is a mistake of the game
    return scaled.copy(QRect(corner, s_thumbnailSize)).convertToFormat(QImage::Format_RGB32);
}
}  // namespace

GalleryModel::GalleryModel(QObject* parent) : QAbstractListModel(parent), m_thumbnails(s_cacheKilobytes)
{
    m_threads.setMaxThreadCount(s_threads);
    // several files may change at once
    m_refreshTimer.setSingleShot(true);
    m_refreshTimer.setInterval(400);
    connect(&m_refreshTimer, &QTimer::timeout, this, &GalleryModel::refresh);
    const auto refreshSoon = [this] { m_refreshTimer.start(); };
    connect(&m_folders, &QFileSystemWatcher::directoryChanged, this, refreshSoon);
    auto* instances = APPLICATION->instances();
    connect(instances, &QAbstractItemModel::modelReset, this, refreshSoon);
    connect(instances, &QAbstractItemModel::rowsInserted, this, refreshSoon);
    connect(instances, &QAbstractItemModel::rowsRemoved, this, refreshSoon);
    connect(instances, &QAbstractItemModel::dataChanged, this, refreshSoon);

    connect(&m_scan, &QFutureWatcherBase::finished, this, [this] {
        setShots(m_scan.result());
        m_ready = true;
        emit refreshed();
        if (std::exchange(m_refreshAgain, false)) {
            refresh();
        }
    });
}

GalleryModel::~GalleryModel()
{
    m_threads.clear();
    m_threads.waitForDone();
    m_scan.waitForFinished();
}

int GalleryModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_shots.size());
}

QVariant GalleryModel::data(const QModelIndex& index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid)) {
        return {};
    }
    const auto& shot = m_shots.at(index.row());
    switch (role) {
        case Qt::DisplayRole:
            return QFileInfo(shot.path).completeBaseName();
        case Qt::DecorationRole:
            if (const auto* thumbnail = m_thumbnails.object(shot.path); thumbnail != nullptr) {
                return *thumbnail;
            }
            const_cast<GalleryModel*>(this)->requestThumbnail(shot.path);
            return {};
        case PathRole:
            return shot.path;
        case InstanceIdRole:
            return shot.instanceId;
        case DateRole:
            return shot.date;
        default:
            return {};
    }
}

void GalleryModel::refresh()
{
    m_refreshTimer.stop();
    if (m_scan.isRunning()) {
        m_refreshAgain = true;
        return;
    }
    QList<Folder> folders;
    QStringList existing;
    const auto* instances = APPLICATION->instances();
    for (int i = 0; i < instances->count(); ++i) {
        const auto* instance = instances->at(i);
        const QString path = FS::PathCombine(instance->gameRoot(), "screenshots");
        folders.append({ instance->id(), path });
        if (QFileInfo(path).isDir()) {
            existing.append(path);
        }
    }

    // a folder that was deleted and created again has to be added again
    const QStringList watched = m_folders.directories();
    for (const auto& path : watched) {
        if (!existing.contains(path)) {
            m_folders.removePath(path);
        }
    }
    for (const auto& path : existing) {
        if (!watched.contains(path)) {
            m_folders.addPath(path);
        }
    }
    m_scan.setFuture(QtConcurrent::run(readFolders, folders));
}

void GalleryModel::setShots(const QList<GalleryShot>& shots)
{
    if (shots == m_shots) {
        return;
    }
    const auto key = [](const GalleryShot& shot) {
        return shot.instanceId + '\n' + shot.path + '\n' + QString::number(shot.modified.toMSecsSinceEpoch()) + (shot.repeated ? '1' : '0');
    };
    QSet<QString> before;
    for (const auto& shot : std::as_const(m_shots)) {
        before.insert(key(shot));
    }
    QSet<QString> after;
    for (const auto& shot : shots) {
        after.insert(key(shot));
        if (!before.contains(key(shot))) {
            // new, or written again
            m_thumbnails.remove(shot.path);
            m_failed.remove(shot.path);
        }
    }

    constexpr qsizetype manyChanges = 200;
    if ((before - after).size() + (after - before).size() > manyChanges) {
        beginResetModel();
        m_shots = shots;
        endResetModel();
        return;
    }
    // keeps the selection and the position of the view
    for (int row = static_cast<int>(m_shots.size()) - 1; row >= 0; --row) {
        if (!after.contains(key(m_shots.at(row)))) {
            beginRemoveRows({}, row, row);
            m_shots.removeAt(row);
            endRemoveRows();
        }
    }
    for (int row = 0; row < shots.size(); ++row) {
        if (row >= m_shots.size() || m_shots.at(row) != shots.at(row)) {
            beginInsertRows({}, row, row);
            m_shots.insert(row, shots.at(row));
            endInsertRows();
        }
    }
}

void GalleryModel::requestThumbnail(const QString& path)
{
    if (m_failed.contains(path) || m_loading.contains(path)) {
        return;
    }
    m_queue.removeOne(path);
    m_queue.append(path);
    if (m_queue.size() > s_queueLimit) {
        // no longer in view; asked for again when it is
        m_queue.removeFirst();
    }
    startThumbnails();
}

void GalleryModel::startThumbnails()
{
    while (!m_queue.isEmpty() && m_loading.size() < s_threads) {
        const QString path = m_queue.takeLast();
        m_loading.insert(path);
        m_threads.start([this, path] {
            const QImage image = loadThumbnail(path);
            QMetaObject::invokeMethod(this, [this, path, image] { thumbnailLoaded(path, image); }, Qt::QueuedConnection);
        });
    }
}

void GalleryModel::thumbnailLoaded(const QString& path, const QImage& image)
{
    m_loading.remove(path);
    if (image.isNull()) {
        m_failed.insert(path);
    } else {
        m_thumbnails.insert(path, new QPixmap(QPixmap::fromImage(image)), image.sizeInBytes() / 1024);
        for (int row = 0; row < m_shots.size(); ++row) {
            if (m_shots.at(row).path == path) {
                emit dataChanged(index(row), index(row), { Qt::DecorationRole });
            }
        }
    }
    startThumbnails();
}

void GalleryFilter::setInstance(const QString& id)
{
    if (m_instance != id) {
        m_instance = id;
        invalidateFilter();
    }
}

void GalleryFilter::setDates(QDate from, QDate to)
{
    if (m_from != from || m_to != to) {
        m_from = from;
        m_to = to;
        invalidateFilter();
    }
}

QHash<QString, int> GalleryFilter::counts() const
{
    QHash<QString, int> result;
    for (const auto& shot : static_cast<GalleryModel*>(sourceModel())->shots()) {
        const int count = acceptsDate(shot) ? 1 : 0;
        // also the ones without any, so that they are known to have screenshots in other dates
        result[shot.instanceId] += count;
        if (!shot.repeated) {
            result[QString()] += count;
        }
    }
    return result;
}

bool GalleryFilter::filterAcceptsRow(int row, const QModelIndex& /*parent*/) const
{
    const auto& shot = static_cast<GalleryModel*>(sourceModel())->shots().at(row);
    return (m_instance.isEmpty() ? !shot.repeated : shot.instanceId == m_instance) && acceptsDate(shot);
}

bool GalleryFilter::acceptsDate(const GalleryShot& shot) const
{
    const QDate date = shot.date.date();
    return (!m_from.isValid() || date >= m_from) && (!m_to.isValid() || date <= m_to);
}
