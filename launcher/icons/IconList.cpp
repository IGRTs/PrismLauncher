// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (C) 2022 Sefa Eyeoglu <contact@scrumplex.net>
 *  Copyright (c) 2023 Trial97 <alexandru.tripon97@gmail.com>
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <https://www.gnu.org/licenses/>.
 *
 * This file incorporates work covered by the following copyright and
 * permission notice:
 *
 *      Copyright 2013-2021 MultiMC Contributors
 *
 *      Licensed under the Apache License, Version 2.0 (the "License");
 *      you may not use this file except in compliance with the License.
 *      You may obtain a copy of the License at
 *
 *          http://www.apache.org/licenses/LICENSE-2.0
 *
 *      Unless required by applicable law or agreed to in writing, software
 *      distributed under the License is distributed on an "AS IS" BASIS,
 *      WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *      See the License for the specific language governing permissions and
 *      limitations under the License.
 */

#include "IconList.h"
#include <FileSystem.h>
#include <QDebug>
#include <QFileSystemWatcher>
#include <QHash>
#include <QMap>
#include <QMimeData>
#include <QPixmap>
#include <QSet>
#include <QUrl>
#include "Application.h"
#include "icons/IconUtils.h"
#include "settings/SettingsObject.h"

namespace {
const QString s_defaultIcon = QStringLiteral("block_grass");

struct BlockIcon {
    const char* key;
    const char* name;
};

/// The blocks of the game, in the order that they are shown
constexpr BlockIcon s_blockIcons[] = {
    { "block_grass", QT_TRANSLATE_NOOP("IconList", "Grass block") },
    { "block_stone", QT_TRANSLATE_NOOP("IconList", "Stone") },
    { "block_cobblestone", QT_TRANSLATE_NOOP("IconList", "Cobblestone") },
    { "block_mossy_cobblestone", QT_TRANSLATE_NOOP("IconList", "Mossy cobblestone") },
    { "block_deepslate", QT_TRANSLATE_NOOP("IconList", "Deepslate") },
    { "block_dirt", QT_TRANSLATE_NOOP("IconList", "Dirt block") },
    { "block_podzol", QT_TRANSLATE_NOOP("IconList", "Podzol") },
    { "block_mycelium", QT_TRANSLATE_NOOP("IconList", "Mycelium") },
    { "block_moss", QT_TRANSLATE_NOOP("IconList", "Moss block") },
    { "block_sand", QT_TRANSLATE_NOOP("IconList", "Sand") },
    { "block_gravel", QT_TRANSLATE_NOOP("IconList", "Gravel") },
    { "block_snow", QT_TRANSLATE_NOOP("IconList", "Snow block") },
    { "block_ice", QT_TRANSLATE_NOOP("IconList", "Blue ice") },
    { "block_oak_log", QT_TRANSLATE_NOOP("IconList", "Oak log") },
    { "block_oak_planks", QT_TRANSLATE_NOOP("IconList", "Oak planks") },
    { "block_oak_leaves", QT_TRANSLATE_NOOP("IconList", "Oak leaves") },
    { "block_cherry_log", QT_TRANSLATE_NOOP("IconList", "Cherry log") },
    { "block_cherry_leaves", QT_TRANSLATE_NOOP("IconList", "Cherry leaves") },
    { "block_bricks", QT_TRANSLATE_NOOP("IconList", "Bricks") },
    { "block_bookshelf", QT_TRANSLATE_NOOP("IconList", "Bookshelf") },
    { "block_crafting_table", QT_TRANSLATE_NOOP("IconList", "Crafting table") },
    { "block_furnace", QT_TRANSLATE_NOOP("IconList", "Furnace") },
    { "block_chest", QT_TRANSLATE_NOOP("IconList", "Chest") },
    { "block_barrel", QT_TRANSLATE_NOOP("IconList", "Barrel") },
    { "block_tnt", QT_TRANSLATE_NOOP("IconList", "TNT block") },
    { "block_note_block", QT_TRANSLATE_NOOP("IconList", "Note block") },
    { "block_jukebox", QT_TRANSLATE_NOOP("IconList", "Jukebox") },
    { "block_observer", QT_TRANSLATE_NOOP("IconList", "Observer") },
    { "block_piston", QT_TRANSLATE_NOOP("IconList", "Piston") },
    { "block_target", QT_TRANSLATE_NOOP("IconList", "Target") },
    { "block_redstone_lamp", QT_TRANSLATE_NOOP("IconList", "Redstone lamp") },
    { "block_command_block", QT_TRANSLATE_NOOP("IconList", "Command block") },
    { "block_hay", QT_TRANSLATE_NOOP("IconList", "Hay bale") },
    { "block_pumpkin", QT_TRANSLATE_NOOP("IconList", "Carved pumpkin") },
    { "block_jack_o_lantern", QT_TRANSLATE_NOOP("IconList", "Jack o'Lantern") },
    { "block_melon", QT_TRANSLATE_NOOP("IconList", "Melon") },
    { "block_bee_nest", QT_TRANSLATE_NOOP("IconList", "Bee nest") },
    { "block_honeycomb", QT_TRANSLATE_NOOP("IconList", "Honeycomb block") },
    { "block_sponge", QT_TRANSLATE_NOOP("IconList", "Sponge") },
    { "block_slime", QT_TRANSLATE_NOOP("IconList", "Slime block") },
    { "block_coal_block", QT_TRANSLATE_NOOP("IconList", "Block of coal") },
    { "block_iron_block", QT_TRANSLATE_NOOP("IconList", "Block of iron") },
    { "block_copper_block", QT_TRANSLATE_NOOP("IconList", "Block of copper") },
    { "block_gold_block", QT_TRANSLATE_NOOP("IconList", "Block of gold") },
    { "block_redstone_block", QT_TRANSLATE_NOOP("IconList", "Block of redstone") },
    { "block_lapis_block", QT_TRANSLATE_NOOP("IconList", "Block of lapis lazuli") },
    { "block_emerald_block", QT_TRANSLATE_NOOP("IconList", "Block of emerald") },
    { "block_diamond_block", QT_TRANSLATE_NOOP("IconList", "Block of diamond") },
    { "block_netherite_block", QT_TRANSLATE_NOOP("IconList", "Block of netherite") },
    { "block_amethyst", QT_TRANSLATE_NOOP("IconList", "Block of amethyst") },
    { "block_coal_ore", QT_TRANSLATE_NOOP("IconList", "Coal ore") },
    { "block_iron_ore", QT_TRANSLATE_NOOP("IconList", "Iron ore") },
    { "block_gold_ore", QT_TRANSLATE_NOOP("IconList", "Gold ore") },
    { "block_redstone_ore", QT_TRANSLATE_NOOP("IconList", "Redstone ore") },
    { "block_lapis_ore", QT_TRANSLATE_NOOP("IconList", "Lapis lazuli ore") },
    { "block_emerald_ore", QT_TRANSLATE_NOOP("IconList", "Emerald ore") },
    { "block_diamond_ore", QT_TRANSLATE_NOOP("IconList", "Diamond ore") },
    { "block_obsidian", QT_TRANSLATE_NOOP("IconList", "Obsidian") },
    { "block_crying_obsidian", QT_TRANSLATE_NOOP("IconList", "Crying obsidian") },
    { "block_netherrack", QT_TRANSLATE_NOOP("IconList", "Netherrack") },
    { "block_crimson_nylium", QT_TRANSLATE_NOOP("IconList", "Crimson nylium") },
    { "block_warped_nylium", QT_TRANSLATE_NOOP("IconList", "Warped nylium") },
    { "block_soul_sand", QT_TRANSLATE_NOOP("IconList", "Soul sand") },
    { "block_magma", QT_TRANSLATE_NOOP("IconList", "Magma block") },
    { "block_glowstone", QT_TRANSLATE_NOOP("IconList", "Glowstone") },
    { "block_nether_bricks", QT_TRANSLATE_NOOP("IconList", "Nether bricks") },
    { "block_ancient_debris", QT_TRANSLATE_NOOP("IconList", "Ancient debris") },
    { "block_respawn_anchor", QT_TRANSLATE_NOOP("IconList", "Respawn anchor") },
    { "block_end_stone", QT_TRANSLATE_NOOP("IconList", "End stone") },
    { "block_purpur", QT_TRANSLATE_NOOP("IconList", "Purpur block") },
    { "block_prismarine", QT_TRANSLATE_NOOP("IconList", "Prismarine") },
    { "block_sea_lantern", QT_TRANSLATE_NOOP("IconList", "Sea lantern") },
    { "block_sculk", QT_TRANSLATE_NOOP("IconList", "Sculk") },
};

int blockIconIndex(const QString& key)
{
    static const auto s_indexes = [] {
        QHash<QString, int> indexes;
        for (const auto& block : s_blockIcons) {
            indexes.insert(QLatin1String(block.key), indexes.size());
        }
        return indexes;
    }();
    return s_indexes.value(key, -1);
}
}  // namespace

IconList::IconList(const QStringList& builtinPaths, const QString& path, QObject* parent) : QAbstractListModel(parent)
{
    QSet<QString> builtinNames;

    // add builtin icons
    for (const auto& builtinPath : builtinPaths) {
        QDir instanceIcons(builtinPath);
        auto fileInfoList = instanceIcons.entryInfoList(QDir::Files, QDir::Name);
        for (const auto& fileInfo : fileInfoList) {
            builtinNames.insert(fileInfo.completeBaseName());
        }
    }
    for (const auto& builtinName : builtinNames) {
        addThemeIcon(builtinName);
    }

    m_watcher.reset(new QFileSystemWatcher());
    m_isWatching = false;
    connect(m_watcher.get(), &QFileSystemWatcher::directoryChanged, this, [this] {
        // NOTE: we don't want the path of the subdir, but of the root dir
        directoryChanged(APPLICATION->settings()->get("IconsDir").toString());
    });
    connect(m_watcher.get(), &QFileSystemWatcher::fileChanged, this, &IconList::fileChanged);

    directoryChanged(path);

    // Forces the UI to update, so that lengthy icon names are shown properly from the start
    emit iconUpdated({});
}

bool IconList::addPath(const QString& path)
{
    QDir dir(path);
    if (!dir.exists())
        return false;

    // Add the directory itself
    bool watching = m_watcher->addPath(path);

    // Add all subdirectories
    QFileInfoList entries = dir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QFileInfo& entry : entries) {
        if (m_watcher->addPath(entry.absoluteFilePath())) {
            watching = true;
        }
    }
    return watching;
}

QStringList IconList::getIconFilePaths() const
{
    QStringList iconFiles{};
    for (QFileInfo& topFile : m_dir.entryInfoList(QDir::AllDirs | QDir::Files | QDir::NoDotAndDotDot, QDir::Name)) {
        if (topFile.isDir()) {
            for (QFileInfo& subFile : QDir(topFile.filePath()).entryInfoList(QDir::Files, QDir::Name)) {
                iconFiles.push_back(subFile.absoluteFilePath());
            }
        } else {
            iconFiles.push_back(topFile.absoluteFilePath());
        }
    }
    return iconFiles;
}

QString formatName(const QDir& iconsDir, const QFileInfo& iconFile)
{
    if (iconFile.dir() == iconsDir)
        return iconFile.completeBaseName();

    constexpr auto delimiter = " » ";
    QString relativePathWithoutExtension =
        iconsDir.relativeFilePath(iconFile.dir().path()) + QDir::separator() + iconFile.completeBaseName();
    return relativePathWithoutExtension.replace(QDir::separator(), delimiter);
}

/// Split into a separate function because the preprocessing impedes readability
QSet<QString> toStringSet(const QList<QString>& list)
{
    QSet<QString> set(list.begin(), list.end());
    return set;
}

void IconList::directoryChanged(const QString& path)
{
    QDir newDir(path);
    if (m_dir.absolutePath() != newDir.absolutePath()) {
        m_dir.setPath(path);
        m_dir.refresh();
        if (m_isWatching)
            stopWatching();
        startWatching();
    }
    if (!m_dir.exists() && !FS::ensureFolderPathExists(m_dir.absolutePath()))
        return;
    m_dir.refresh();
    const QStringList newFileNamesList = getIconFilePaths();
    const QSet<QString> newSet = toStringSet(newFileNamesList);
    QSet<QString> currentSet;
    for (const MMCIcon& it : m_icons) {
        if (!it.has(IconType::FileBased))
            continue;
        QFileInfo icon(it.getFilePath());
        currentSet.insert(icon.absoluteFilePath());
    }
    QSet<QString> toRemove = currentSet - newSet;
    QSet<QString> toAdd = newSet - currentSet;

    for (const QString& removedPath : toRemove) {
        qDebug() << "Removing icon" << removedPath;
        QFileInfo removedFile(removedPath);
        QString relativePath = m_dir.relativeFilePath(removedFile.absoluteFilePath());
        QString key = QFileInfo(relativePath).completeBaseName();

        int idx = getIconIndex(key);
        if (idx == -1)
            continue;
        m_icons[idx].remove(FileBased);
        if (m_icons[idx].type() == ToBeDeleted) {
            beginRemoveRows(QModelIndex(), idx, idx);
            m_icons.remove(idx);
            endRemoveRows();
            reindex();
        } else {
            dataChanged(index(idx), index(idx));
        }
        m_watcher->removePath(removedPath);
        emit iconUpdated(key);
    }

    for (const QString& addedPath : toAdd) {
        qDebug() << "Adding icon" << addedPath;

        QFileInfo addfile(addedPath);
        QString relativePath = m_dir.relativeFilePath(addfile.absoluteFilePath());
        QString key = QFileInfo(relativePath).completeBaseName();
        QString name = formatName(m_dir, addfile);

        if (addIcon(key, name, addfile.filePath(), IconType::FileBased)) {
            m_watcher->addPath(addedPath);
            emit iconUpdated(key);
        }
    }
}

void IconList::fileChanged(const QString& path)
{
    qDebug() << "Checking icon" << path;
    QFileInfo checkfile(path);
    if (!checkfile.exists())
        return;
    QString key = m_dir.relativeFilePath(checkfile.absoluteFilePath());
    int idx = getIconIndex(key);
    if (idx == -1)
        return;
    QIcon icon;
    // special handling for jpg and jpeg to go through pixmap to keep the size constant
    if (path.endsWith(".jpg") || path.endsWith(".jpeg")) {
        icon.addPixmap(QPixmap(path));
    } else {
        icon.addFile(path);
    }
    if (icon.availableSizes().empty())
        return;

    m_icons[idx].m_images[IconType::FileBased].icon = icon;
    dataChanged(index(idx), index(idx));
    emit iconUpdated(key);
}

void IconList::startWatching()
{
    auto abs_path = m_dir.absolutePath();
    FS::ensureFolderPathExists(abs_path);
    m_isWatching = addPath(abs_path);
    if (m_isWatching) {
        qDebug() << "Started watching" << abs_path;
    } else {
        qDebug() << "Failed to start watching" << abs_path;
    }
}

void IconList::stopWatching()
{
    m_watcher->removePaths(m_watcher->files());
    m_watcher->removePaths(m_watcher->directories());
    m_isWatching = false;
}

QStringList IconList::mimeTypes() const
{
    QStringList types;
    types << "text/uri-list";
    return types;
}
Qt::DropActions IconList::supportedDropActions() const
{
    return Qt::CopyAction;
}

bool IconList::dropMimeData(const QMimeData* data,
                            Qt::DropAction action,
                            [[maybe_unused]] int row,
                            [[maybe_unused]] int column,
                            [[maybe_unused]] const QModelIndex& parent)
{
    if (action == Qt::IgnoreAction)
        return true;
    // check if the action is supported
    if (!data || !(action & supportedDropActions()))
        return false;

    // files dropped from outside?
    if (data->hasUrls()) {
        auto urls = data->urls();
        QStringList iconFiles;
        for (const auto& url : urls) {
            // only local files may be dropped...
            if (!url.isLocalFile())
                continue;
            iconFiles += url.toLocalFile();
        }
        installIcons(iconFiles);
        return true;
    }
    return false;
}

Qt::ItemFlags IconList::flags(const QModelIndex& index) const
{
    Qt::ItemFlags defaultFlags = QAbstractListModel::flags(index);
    return Qt::ItemIsDropEnabled | defaultFlags;
}

QVariant IconList::data(const QModelIndex& index, int role) const
{
    if (!index.isValid())
        return {};

    int row = index.row();

    if (row < 0 || row >= m_icons.size())
        return {};

    switch (role) {
        case Qt::DecorationRole:
            return m_icons[row].icon();
        case Qt::DisplayRole:
            if (const int block = blockIconIndex(m_icons[row].m_key); block != -1 && m_icons[row].isBuiltIn()) {
                return tr(s_blockIcons[block].name);
            }
            return m_icons[row].name();
        case Qt::UserRole:
            return m_icons[row].m_key;
        case BlockOrderRole:
            return blockIconIndex(m_icons[row].m_key);
        default:
            return {};
    }
}

int IconList::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : m_icons.size();
}

void IconList::installIcons(const QStringList& iconFiles)
{
    for (const QString& file : iconFiles)
        installIcon(file, {});
}

void IconList::installIcon(const QString& file, const QString& name)
{
    QFileInfo fileinfo(file);
    if (!fileinfo.isReadable() || !fileinfo.isFile())
        return;

    if (!IconUtils::isIconSuffix(fileinfo.suffix()))
        return;

    const auto target = FS::getSafePathInRoot(getDirectory(), name.isEmpty() ? fileinfo.fileName() : name);
    if (!target.has_value()) {
        qWarning() << "Installing icon to list -" << target.error();
        return;
    }
    QFile::copy(file, target.value());
}

bool IconList::iconFileExists(const QString& key) const
{
    auto iconEntry = icon(key);
    return iconEntry && iconEntry->has(IconType::FileBased);
}

/// Returns the icon with the given key or nullptr if it doesn't exist.
const MMCIcon* IconList::icon(const QString& key) const
{
    int iconIdx = getIconIndex(key);
    if (iconIdx == -1)
        return nullptr;
    return &m_icons[iconIdx];
}

bool IconList::deleteIcon(const QString& key)
{
    return iconFileExists(key) && FS::deletePath(icon(key)->getFilePath());
}

bool IconList::trashIcon(const QString& key)
{
    return iconFileExists(key) && FS::trash(icon(key)->getFilePath(), nullptr);
}

bool IconList::addThemeIcon(const QString& key)
{
    auto iter = m_nameIndex.find(key);
    if (iter != m_nameIndex.end()) {
        auto& oldOne = m_icons[*iter];
        oldOne.replace(Builtin, key);
        dataChanged(index(*iter), index(*iter));
        return true;
    }
    // add a new icon
    beginInsertRows(QModelIndex(), m_icons.size(), m_icons.size());
    {
        MMCIcon mmc_icon;
        mmc_icon.m_name = key;
        mmc_icon.m_key = key;
        mmc_icon.replace(Builtin, key);
        m_icons.push_back(mmc_icon);
        m_nameIndex[key] = m_icons.size() - 1;
    }
    endInsertRows();
    return true;
}

bool IconList::addIcon(const QString& key, const QString& name, const QString& path, const IconType type)
{
    // replace the icon even? is the input valid?
    QIcon icon;
    // special handling for jpg and jpeg to go through pixmap to keep the size constant
    if (path.endsWith(".jpg") || path.endsWith(".jpeg")) {
        icon.addPixmap(QPixmap(path));
    } else {
        icon.addFile(path);
    }

    if (icon.isNull())
        return false;
    auto iter = m_nameIndex.find(key);
    if (iter != m_nameIndex.end()) {
        auto& oldOne = m_icons[*iter];
        oldOne.replace(type, icon, path);
        dataChanged(index(*iter), index(*iter));
        return true;
    }
    // add a new icon
    beginInsertRows(QModelIndex(), m_icons.size(), m_icons.size());
    {
        MMCIcon mmc_icon;
        mmc_icon.m_name = name;
        mmc_icon.m_key = key;
        mmc_icon.replace(type, icon, path);
        m_icons.push_back(mmc_icon);
        m_nameIndex[key] = m_icons.size() - 1;
    }
    endInsertRows();
    return true;
}

void IconList::saveIcon(const QString& key, const QString& path, const char* format) const
{
    auto icon = getIcon(key);
    auto pixmap = icon.pixmap(128, 128);
    pixmap.save(path, format);
}

void IconList::reindex()
{
    m_nameIndex.clear();
    for (int i = 0; i < m_icons.size(); i++) {
        m_nameIndex[m_icons[i].m_key] = i;
    }
}

QIcon IconList::getIcon(const QString& key) const
{
    int iconIndex = getIconIndex(key);

    if (iconIndex != -1)
        return m_icons[iconIndex].icon();

    // Fallback for icons that don't exist.b
    iconIndex = getIconIndex(s_defaultIcon);

    if (iconIndex != -1)
        return m_icons[iconIndex].icon();
    return {};
}

int IconList::getIconIndex(const QString& key) const
{
    auto iter = m_nameIndex.find(key == "default" ? s_defaultIcon : key);
    if (iter != m_nameIndex.end())
        return *iter;

    return -1;
}

QString IconList::getDirectory() const
{
    return m_dir.absolutePath();
}

/// Returns the directory of the icon with the given key or the default directory if it's a builtin icon.
QString IconList::iconDirectory(const QString& key) const
{
    for (const auto& mmcIcon : m_icons) {
        if (mmcIcon.m_key == key && mmcIcon.has(IconType::FileBased)) {
            QFileInfo iconFile(mmcIcon.getFilePath());
            return iconFile.dir().path();
        }
    }
    return getDirectory();
}
