// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (c) 2023-2024 Trial97 <alexandru.tripon97@gmail.com>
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
 */

#include "SkinActions.h"

#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QUrl>

#include "Application.h"
#include "FileSystem.h"
#include "Json.h"
#include "minecraft/auth/Parsers.h"
#include "minecraft/skins/SkinList.h"
#include "minecraft/skins/SkinModel.h"
#include "minecraft/skins/SkinRequests.h"
#include "net/NetJob.h"
#include "net/RPCSink.h"
#include "net/Request.h"
#include "ui/dialogs/CustomMessageBox.h"
#include "ui/dialogs/ProgressDialog.h"

namespace {
/// These texts came from the skin dialog, and are already translated there
QString text(const char* source)
{
    return QCoreApplication::translate("SkinManageDialog", source);
}
}  // namespace

bool SkinActions::upload(QWidget* parent,
                         const MinecraftAccountPtr& account,
                         const QString& path,
                         const QString& variant,
                         const QString& capeId)
{
    if (!QFile::exists(path)) {
        CustomMessageBox::selectable(parent, text("Skin Upload"), text("Skin file does not exist!"), QMessageBox::Warning)->exec();
        return false;
    }

    ProgressDialog prog(parent);
    NetJob::Ptr skinUpload{ new NetJob(text("Change skin"), APPLICATION->network(), 1) };
    skinUpload->addNetAction(makeSkinUploadRequest(account->accessToken(), path, variant));
    if (capeId != account->accountData()->minecraftProfile.currentCape) {
        skinUpload->addNetAction(makeCapeChangeRequest(account->accessToken(), capeId));
    }
    skinUpload->addTask(account->refresh().staticCast<Task>());

    if (prog.execWithTask(skinUpload.get()) != QDialog::Accepted) {
        CustomMessageBox::selectable(parent, text("Skin Upload"), text("Failed to upload skin!"), QMessageBox::Warning)->exec();
        return false;
    }
    return true;
}

QString SkinActions::addFromUrl(QWidget* parent, SkinList& skins, const QString& address)
{
    auto url = QUrl(address);
    if (!url.isValid()) {
        CustomMessageBox::selectable(parent, text("Invalid url"), text("Invalid url"), QMessageBox::Critical)->show();
        return {};
    }

    NetJob::Ptr job{ new NetJob(text("Download skin"), APPLICATION->network()) };
    job->setAskRetry(false);

    auto path = FS::PathCombine(skins.getDir(), url.fileName());
    job->addNetAction(Net::Request::makeFile(url, path));
    ProgressDialog dlg(parent);
    dlg.execWithTask(job.get());
    SkinModel s(path);
    if (!s.isValid()) {
        CustomMessageBox::selectable(parent, text("URL is not a valid skin"),
                                     QFileInfo::exists(path) ? text("Skin images must be 64x64 or 64x32 pixel PNG files.")
                                                             : text("Unable to download the skin: '%1'.").arg(address),
                                     QMessageBox::Critical)
            ->show();
        QFile::remove(path);
        return {};
    }
    if (QFileInfo(path).suffix().isEmpty()) {
        QFile::rename(path, path + ".png");
    }
    return s.name();
}

QString SkinActions::addFromPlayer(QWidget* parent, SkinList& skins, const MinecraftAccountPtr& account, const QString& player)
{
    if (player.isEmpty()) {
        return {};
    }
    MinecraftProfile mcProfile;
    auto path = FS::PathCombine(skins.getDir(), FS::RemoveInvalidFilenameChars(player) + ".png");

    NetJob::Ptr job{ new NetJob(text("Download user skin"), APPLICATION->network(), 1) };
    job->setAskRetry(false);

    auto downloadSkin = Net::Request::makeFile(QUrl(), path);
    // use a valid url to trick the make to actually create the task
    // the actual url will be set in the getUUID parse function
    auto [getProfile, a] = Net::RPC::make<bool>({ { .url = { "https://sessionserver.mojang.com/session/minecraft/profile/" } },
                                                  [downloadSkin, &mcProfile](const auto& v) -> Result<bool> {
                                                      TRY(Parsers::parseMinecraftProfileMojang(v, mcProfile))
                                                      downloadSkin->setUrl(mcProfile.skin.url);
                                                      return {};
                                                  } });
    auto [getUUID, b] = Net::RPC::make<bool>({ { .url = "https://api.minecraftservices.com/minecraft/profile/lookup/name/" +
                                                        QString::fromLatin1(QUrl::toPercentEncoding(player)) },
                                               [&getProfile](const auto& v) -> Result<bool> {
                                                   TRY_INTO(auto root, Json::requireObject(v, "Minecraft profile lookup"))
                                                   auto id = root["id"].toString();
                                                   if (id.isEmpty()) {
                                                       return std::unexpected(text("user id is empty"));
                                                   }
                                                   getProfile->setUrl("https://sessionserver.mojang.com/session/minecraft/profile/" + id);
                                                   return {};
                                               } });

    QString failReason;
    ProgressDialog dlg(parent);

    QObject::connect(getUUID.get(), &Task::failed, &dlg, [&failReason](const QString& reason) {
        qCritical() << "Couldn't get user UUID:" << reason;
        failReason = text("failed to get user UUID");
    });
    QObject::connect(getProfile.get(), &Task::failed, &dlg, [&failReason](const QString& reason) {
        qCritical() << "Couldn't get user profile:" << reason;
        failReason = text("failed to get user profile");
    });
    QObject::connect(downloadSkin.get(), &Task::failed, &dlg, [&failReason](const QString& reason) {
        qCritical() << "Couldn't download skin:" << reason;
        failReason = text("failed to download skin");
    });

    job->addNetAction(getUUID);
    job->addNetAction(getProfile);
    job->addNetAction(downloadSkin);
    dlg.execWithTask(job.get());

    SkinModel s(path);
    if (!s.isValid()) {
        if (failReason.isEmpty()) {
            failReason = text("the skin is invalid");
        }
        CustomMessageBox::selectable(parent, text("Username not found"),
                                     text("Unable to find the skin for '%1'\n because: %2.").arg(player, failReason), QMessageBox::Critical)
            ->show();
        QFile::remove(path);
        return {};
    }
    s.setModel(mcProfile.skin.variant.toUpper() == "SLIM" ? SkinModel::SLIM : SkinModel::CLASSIC);
    s.setURL(mcProfile.skin.url);
    if (account->accountData()->minecraftProfile.capes.contains(mcProfile.currentCape)) {
        s.setCapeId(mcProfile.currentCape);
    }
    skins.updateSkin(&s);
    return s.name();
}
