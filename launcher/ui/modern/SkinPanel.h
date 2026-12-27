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
#include <functional>
#include <memory>

#include "Panel.h"
#include "minecraft/auth/MinecraftAccount.h"
#include "minecraft/skins/SkinModel.h"

class AccountButton;
class ModernButton;
class QGridLayout;
class QLabel;
class QMenu;
class SkinList;
class SkinStage;
class SkinTile;

/// Shows the skin of the active account and all of the other ones. A skin is only used after confirming it.
class SkinPanel : public Panel {
    Q_OBJECT
   public:
    explicit SkinPanel(QWidget* parent = nullptr);
    ~SkinPanel() override;

    /// Call it again whenever the account changes. May be null.
    void setAccount(const MinecraftAccountPtr& account);
    /// Forgets the skins, so that something else can change them, until resume() is called
    void suspend();
    void resume();
    AccountButton* accountButton() const { return m_accountButton; }

   protected:
    void changeEvent(QEvent* event) override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dropEvent(QDropEvent* event) override;

   private:
    /// How the account would look like
    struct Look {
        QString skin;
        SkinModel::Model model = SkinModel::CLASSIC;
        QString cape;
        bool operator==(const Look&) const = default;
    };

    void retranslate();
    /// Creates the tiles again
    void rebuild();
    /// Updates everything according to the look that is shown
    void refresh();
    Look usedLook() const;
    Look lookOf(const QString& skin) const;
    bool canApply() const;

    void setLook(const Look& look);
    void apply();
    void populateOptions();
    void loadCapes();
    void renameSkin();
    void deleteSkin();
    void addFiles(const QStringList& paths);
    void addWith(const std::function<QString()>& add);

    MinecraftAccountPtr m_account;
    std::unique_ptr<SkinList> m_skins;
    Look m_look;
    bool m_pending = false;
    // account changes are ignored meanwhile
    bool m_suspended = false;

    QLabel* m_title;
    ModernButton* m_addButton;
    SkinStage* m_stage;
    ModernButton* m_undoButton;
    ModernButton* m_applyButton;
    ModernButton* m_usedLabel;
    ModernButton* m_optionsButton;
    QGridLayout* m_grid;
    QList<SkinTile*> m_tiles;
    QMenu* m_addMenu;
    QAction* m_addFile;
    QAction* m_addUrl;
    QAction* m_addPlayer;
    AccountButton* m_accountButton;
};
