// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#pragma once

#include <QListView>
#include <QVariant>
#include <functional>

#include "modplatform/ModIndex.h"

class QComboBox;

/// Shows the versions that a combo box has, with more about each one, and changes what is selected in it
class VersionList : public QListView {
    Q_OBJECT
   public:
    /// @param version returns the one that has the number stored in an item of the combo box, or null
    VersionList(QComboBox* versions, std::function<const ModPlatform::IndexedVersion*(int)> version, QWidget* parent = nullptr);

    void setInstalledVersion(const QVariant& id);

    /// The number of the version, or its name if it does not have one
    static QString shortName(const ModPlatform::IndexedVersion& version);
    static QString dateOf(const ModPlatform::IndexedVersion& version);

   protected:
    void currentChanged(const QModelIndex& current, const QModelIndex& previous) override;

   private:
    /// Selects the same as the combo box
    void synchronize();

    QComboBox* m_versions;
};
