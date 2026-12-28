// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (c) 2022 Jamie Mansfield <jmansfield@cadixdev.org>
 *  Copyright (C) 2022 Sefa Eyeoglu <contact@scrumplex.net>
 *  Copyright (C) 2022 TheKodeToad <TheKodeToad@proton.me>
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

#include "WorldListPage.h"
#include "AssertHelpers.h"
#include "Commandline.h"
#include "minecraft/WorldList.h"
#include "settings/SettingsObject.h"
#include "tasks/ConcurrentTask.h"
#include "ui/dialogs/CustomMessageBox.h"
#include "ui/dialogs/ProgressDialog.h"
#include "ui_WorldListPage.h"

#include <ui/widgets/PageContainer.h>
#include <QClipboard>
#include <QCursor>
#include <QDialogButtonBox>
#include <QEvent>
#include <QInputDialog>
#include <QKeyEvent>
#include <QMenu>
#include <QMessageBox>
#include <QProcess>
#include <QPushButton>
#include <QSortFilterProxyModel>
#include <QTreeView>
#include <Qt>
#include <algorithm>
#include <memory>

#include "FileSystem.h"

#include "DesktopServices.h"
#include "Json.h"
#include "ui/GuiUtil.h"

#include "Application.h"
#include "DataPackPage.h"
#include "settings/Setting.h"
#include "ui/modern/CardDelegate.h"
#include "ui/modern/DetailsPanel.h"
#include "ui/modern/GlyphButton.h"
#include "ui/modern/Glyphs.h"
#include "ui/modern/ModernStyle.h"
#include "ui/modern/SortBar.h"
#include "ui/modern/WindowFrame.h"

namespace {
class WorldListProxyModel : public QSortFilterProxyModel {
   public:
    explicit WorldListProxyModel(QObject* parent) : QSortFilterProxyModel(parent) {}

   protected:
    bool lessThan(const QModelIndex& left, const QModelIndex& right) const override
    {
        const auto order = QPartialOrdering(QVariant::compare(left.data(sortRole()), right.data(sortRole())));
        const bool isText = left.column() == WorldList::NameColumn || left.column() == WorldList::GameModeColumn;
        if (!isText && order != QPartialOrdering::Equivalent) {
            return order == QPartialOrdering::Less;
        }
        if (isText) {
            const int result = QString::localeAwareCompare(left.data().toString(), right.data().toString());
            if (result != 0) {
                return result < 0;
            }
        }
        // the names are always in alphabetical order
        const int result =
            QString::localeAwareCompare(left.data(WorldList::NameRole).toString(), right.data(WorldList::NameRole).toString());
        return sortOrder() == Qt::AscendingOrder ? result < 0 : result > 0;
    }
};

QIcon worldIcon(const QModelIndex& index)
{
    const auto iconFile = index.data(WorldList::IconFileRole).toString();
    // NOTE: Minecraft uses the same placeholder for servers AND worlds
    return !iconFile.isNull() ? QIcon(iconFile) : QIcon::fromTheme("unknown_server");
}

QVariant column(const QModelIndex& index, int column)
{
    return index.siblingAtColumn(column).data();
}
}  // namespace

WorldListPage::WorldListPage(MinecraftInstance* inst, WorldList* worlds, QWidget* parent)
    : QMainWindow(parent), m_inst(inst), m_ui(new Ui::WorldListPage), m_worlds(worlds), m_worldToolsMenu(new QMenu(this))
{
    m_ui->setupUi(this);

    // its actions are for the context menu, everything has a button in the page
    m_ui->toolBar->insertSpacer(m_ui->actionRefresh);
    m_ui->toolBar->hide();

    m_proxy = new WorldListProxyModel(this);
    m_proxy->setSourceModel(m_worlds);
    m_proxy->setFilterCaseSensitivity(Qt::CaseInsensitive);
    m_proxy->setFilterKeyColumn(WorldList::NameColumn);
    m_ui->worldTreeView->setModel(m_proxy);
    m_ui->worldTreeView->installEventFilter(this);
    m_ui->worldTreeView->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_ui->worldTreeView, &QTreeView::customContextMenuRequested, this, &WorldListPage::ShowContextMenu);
    connect(m_ui->worldTreeView, &QAbstractItemView::activated, this, [this] {
        if (m_ui->actionJoin->isEnabled()) {
            on_actionJoin_triggered();
        }
    });

    createList();
    createActions();
    createPanel();

    connect(m_ui->worldTreeView->selectionModel(), &QItemSelectionModel::selectionChanged, this, &WorldListPage::worldChanged);
    connect(m_proxy, &QAbstractItemModel::rowsInserted, this, &WorldListPage::updateSummary);
    connect(m_proxy, &QAbstractItemModel::rowsRemoved, this, &WorldListPage::worldChanged);
    connect(m_proxy, &QAbstractItemModel::modelReset, this, &WorldListPage::worldChanged);
    connect(m_proxy, &QAbstractItemModel::dataChanged, this, &WorldListPage::worldChanged);

    m_ui->actionWorldTools->setMenu(m_worldToolsMenu);
    connect(m_ui->actionWorldTools, &QAction::triggered, this, [this] {
        if (getSelectedWorld().isValid() && !m_worldToolsMenu->isEmpty()) {
            m_worldToolsMenu->popup(QCursor::pos());
        }
    });
    connect(APPLICATION->settings()->getSetting("WorldTools").get(), &Setting::SettingChanged, this, [this] { populateWorldToolsMenu(); });

    worldChanged();
}

void WorldListPage::createList()
{
    new CardDelegate(m_ui->worldTreeView, WorldList::NameColumn, [this](const QModelIndex& index) {
        CardDelegate::Card card;
        card.icon = worldIcon(index);
        card.title = index.data(WorldList::NameRole).toString();
        const auto played = index.data(WorldList::LastPlayedRole).toDateTime();
        card.details = column(index, WorldList::GameModeColumn).toString();
        if (played.isValid()) {
            card.details += QStringLiteral(" · ") + tr("played on %1").arg(QLocale().toString(played.date(), QLocale::ShortFormat));
        }
        if (index.data(WorldList::LinkedRole).toBool()) {
            card.marks.append({ .icon = QIcon::fromTheme("status-linked"), .text = index.data(Qt::ToolTipRole).toString() });
        }
        card.trailing = column(index, WorldList::SizeColumn).toString();
        card.toolTip = index.data(Qt::ToolTipRole).toString();
        return card;
    });

    const auto option = [](const char* key, const QString& text, int column, Qt::SortOrder order) {
        return SortBar::Option{
            .key = QString::fromLatin1(key), .text = text, .column = column, .firstOrder = order, .role = Qt::UserRole
        };
    };
    auto* sortBar = new SortBar(m_ui->worldTreeView, m_proxy,
                                { option("LastPlayed", tr("Last Played"), WorldList::LastPlayedColumn, Qt::DescendingOrder),
                                  option("Name", tr("Name"), WorldList::NameColumn, Qt::AscendingOrder),
                                  option("Size", tr("Size"), WorldList::SizeColumn, Qt::DescendingOrder),
                                  option("GameMode", tr("Mode"), WorldList::GameModeColumn, Qt::AscendingOrder) },
                                m_ui->listPanel);
    m_ui->listLayout->insertWidget(0, sortBar);
    const auto setting = APPLICATION->settings()->getOrRegisterSetting("UI/Worlds_Page/SortBy", QString());
    sortBar->restoreState(setting->get().toString());
    connect(sortBar, &SortBar::changed, this, [sortBar, setting] { setting->set(sortBar->state()); });

    m_ui->filterEdit->addAction(Glyphs::icon(QStringLiteral("search"), &Glyphs::mutedColor), QLineEdit::LeadingPosition);
    connect(m_ui->filterEdit, &QLineEdit::textChanged, this, [this](const QString& text) {
        m_proxy->setFilterFixedString(text);
        updateSummary();
    });
}

void WorldListPage::createActions()
{
    const auto add = [this](const QString& glyph, QAction* action, const QString& text,
                            GlyphButton::Kind kind = GlyphButton::Kind::Normal) {
        auto* button = new GlyphButton(glyph, kind, m_ui->centralwidget);
        button->bindAction(action, text);
        m_ui->topLayout->addWidget(button);
    };
    add(QStringLiteral("refresh"), m_ui->actionRefresh, {});
    add(QStringLiteral("folder"), m_ui->actionView_Folder, {});
    add(QStringLiteral("plus"), m_ui->actionAdd, tr("Add World"), GlyphButton::Kind::Primary);
}

void WorldListPage::createPanel()
{
    m_panel = new DetailsPanel(m_ui->centralwidget);

    const auto iconButton = [](const QString& glyph, QAction* action, QWidget* parent, GlyphButton::Kind kind = GlyphButton::Kind::Normal) {
        auto* button = new GlyphButton(glyph, kind, parent);
        button->bindIconAction(action);
        return button;
    };
    const auto textButton = [](const QString& glyph, QAction* action, QWidget* parent, const QString& text = {},
                               GlyphButton::Kind kind = GlyphButton::Kind::Normal) {
        auto* button = new GlyphButton(glyph, kind, parent);
        button->bindAction(action, text);
        button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        return button;
    };

    // with a single one
    auto* actions = new QWidget(m_panel);
    auto* joinButton = textButton(QStringLiteral("play"), m_ui->actionJoin, actions, tr("Join"), GlyphButton::Kind::Primary);
    joinButton->setCentered(true);
    auto* row = new QHBoxLayout(actions);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(6);
    row->addWidget(joinButton, 1);
    row->addWidget(iconButton(QStringLiteral("pencil"), m_ui->actionRename, actions));
    row->addWidget(iconButton(QStringLiteral("duplicate"), m_ui->actionCopy, actions));
    row->addWidget(iconButton(QStringLiteral("delete"), m_ui->actionRemove, actions, GlyphButton::Kind::Danger));
    row->addStretch();
    m_panel->setActions(actions);

    auto* more = new QWidget(m_panel);
    auto* column = new QVBoxLayout(more);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(6);
    column->addWidget(textButton(QStringLiteral("box"), m_ui->actionData_Packs, more));
    column->addWidget(textButton(QStringLiteral("sprout"), m_ui->actionCopy_Seed, more));
    column->addWidget(textButton(QStringLiteral("wrench"), m_ui->actionWorldTools, more));
    column->addWidget(textButton(QStringLiteral("image"), m_ui->actionReset_Icon, more));
    m_panel->setMoreActions(more);

    // with more than one
    auto* common = new QWidget(m_panel);
    auto* commonRow = new QHBoxLayout(common);
    commonRow->setContentsMargins(0, 0, 0, 0);
    commonRow->setSpacing(6);
    commonRow->addWidget(textButton(QStringLiteral("image"), m_ui->actionReset_Icon, common), 1);
    commonRow->addWidget(iconButton(QStringLiteral("delete"), m_ui->actionRemove, common, GlyphButton::Kind::Danger));
    m_panel->setCommonActions(common);

    m_ui->pageLayout->removeWidget(m_ui->listPanel);
    m_ui->pageLayout->addWidget(new DetailsSplitter(m_ui->listPanel, m_panel, m_ui->centralwidget), 1);
}

void WorldListPage::updatePanel()
{
    const auto selected = m_ui->worldTreeView->selectionModel()->selectedRows();
    if (selected.isEmpty()) {
        m_panel->showMessage(tr("Select a world to see more about it"));
        return;
    }
    if (selected.size() > 1) {
        QList<std::pair<QIcon, QString>> items;
        for (const auto& index : selected) {
            items.append({ worldIcon(index), index.data(WorldList::NameRole).toString() });
        }
        m_panel->showSeveral(tr("%n worlds selected", "", static_cast<int>(selected.size())), items);
        return;
    }

    const auto& index = selected.first();
    DetailsPanel::Details details;
    details.icon = worldIcon(index);
    details.title = index.data(WorldList::NameRole).toString();
    details.subtitle = column(index, WorldList::GameModeColumn).toString();
    const auto played = index.data(WorldList::LastPlayedRole).toDateTime();
    details.facts = {
        { tr("Played on"), QLocale().toString(played, QLocale::ShortFormat).toHtmlEscaped() },
        { tr("Size"), column(index, WorldList::SizeColumn).toString().toHtmlEscaped() },
        { tr("Folder"), DetailsPanel::breakable(QFileInfo(index.data(WorldList::FolderRole).toString()).fileName()) },
        { tr("Seed"), QString::number(index.data(WorldList::SeedRole).toLongLong()) },
    };
    m_panel->showDetails(details);
}

void WorldListPage::updateSummary()
{
    if (m_container != nullptr) {
        m_container->refreshHeader();
    }
}

QString WorldListPage::summary() const
{
    return tr("%n worlds", "", m_proxy->rowCount());
}

void WorldListPage::openedImpl()
{
    m_worlds->startWatching();

    if ((m_inst == nullptr) || !m_inst->traits().contains("feature:is_quick_play_singleplayer")) {
        m_ui->toolBar->removeAction(m_ui->actionJoin);
    }

    populateWorldToolsMenu();
}

void WorldListPage::closedImpl()
{
    m_worlds->stopWatching();
}

WorldListPage::~WorldListPage()
{
    delete m_ui;
}

void WorldListPage::ShowContextMenu(const QPoint& pos)
{
    auto* menu = m_ui->toolBar->createContextMenu(this, tr("Context menu"));
    menu->exec(m_ui->worldTreeView->mapToGlobal(pos));
    delete menu;
}
QMenu* WorldListPage::createPopupMenu()
{
    QMenu* filteredMenu = QMainWindow::createPopupMenu();
    filteredMenu->removeAction(m_ui->toolBar->toggleViewAction());
    return filteredMenu;
}

bool WorldListPage::shouldDisplay() const
{
    return true;
}

void WorldListPage::retranslate()
{
    m_ui->retranslateUi(this);
}

bool WorldListPage::worldListFilter(QKeyEvent* ev)
{
    if (ev->key() == Qt::Key_Delete) {
        on_actionRemove_triggered();
        return true;
    }
    return QWidget::eventFilter(m_ui->worldTreeView, ev);
}

bool WorldListPage::eventFilter(QObject* obj, QEvent* ev)
{
    if (ev->type() != QEvent::KeyPress) {
        return QWidget::eventFilter(obj, ev);
    }
    auto* keyEvent = static_cast<QKeyEvent*>(ev);
    if (obj == m_ui->worldTreeView) {
        return worldListFilter(keyEvent);
    }
    return QWidget::eventFilter(obj, ev);
}

void WorldListPage::on_actionRemove_triggered()
{
    const auto selected = getSelectedWorlds();
    if (selected.isEmpty()) {
        return;
    }

    QString text;
    if (selected.size() == 1) {
        const auto& world = m_worlds->allWorlds().at(selected.first().row());
        text = tr("You are about to delete \"%1\".\n"
                  "The world may be gone forever (A LONG TIME).\n\n"
                  "Are you sure?")
                   .arg(world.name());
    } else {
        text =
            tr("You are about to delete %n world(s).\n"
               "These worlds may be gone forever (A LONG TIME).\n\n"
               "Are you sure?",
               nullptr, static_cast<int>(selected.size()));
    }

    auto result = CustomMessageBox::selectable(this, tr("Confirm Deletion"), text, QMessageBox::Warning, QMessageBox::Yes | QMessageBox::No,
                                               QMessageBox::No)
                      ->exec();

    if (result != QMessageBox::Yes) {
        return;
    }

    auto task = std::make_unique<ConcurrentTask>(tr("Deleting worlds"));
    for (const auto& index : selected) {
        if (auto deleteTask = m_worlds->createDeleteWorldTask(index.row())) {
            task->addTask(Task::Ptr(deleteTask.release()));
        }
    }

    m_worlds->stopWatching();

    ProgressDialog dialog(this);
    dialog.execWithTask(std::move(task));

    m_worlds->startWatching();
}

void WorldListPage::on_actionView_Folder_triggered()
{
    DesktopServices::openPath(m_worlds->dir().absolutePath(), true);
}

void WorldListPage::on_actionData_Packs_triggered()
{
    QModelIndex index = getSelectedWorld();

    if (!index.isValid()) {
        return;
    }

    if (!worldSafetyNagQuestion(tr("Manage Data Packs"))) {
        return;
    }

    const QString fullPath = m_worlds->data(index, WorldList::FolderRole).toString();
    const QString folder = FS::PathCombine(fullPath, "datapacks");

    auto* dialog = new QDialog(this);
    dialog->setWindowTitle(tr("Data packs for %1").arg(m_worlds->data(index, WorldList::NameRole).toString()));
    dialog->setWindowModality(Qt::WindowModal);

    dialog->resize(static_cast<int>(std::max(0.5 * window()->width(), 820.0)),
                   static_cast<int>(std::max(0.75 * window()->height(), 480.0)));

    GenericPageProvider provider(dialog->windowTitle());

    bool isIndexed = !APPLICATION->settings()->get("ModMetadataDisabled").toBool();
    m_datapackModel = std::make_unique<DataPackFolderModel>(folder, m_inst, isIndexed, true);

    provider.addPageCreator([this] { return new DataPackPage(m_inst, m_datapackModel.get(), this); });

    auto* layout = new QVBoxLayout(dialog);

    auto* focusStealer = new QPushButton(dialog);
    layout->addWidget(focusStealer);
    focusStealer->setDefault(true);
    focusStealer->hide();

    auto* pageContainer = new PageContainer(&provider, {}, dialog);
    pageContainer->hidePageList();
    layout->addWidget(pageContainer);

    auto* buttonBox = new QDialogButtonBox(QDialogButtonBox::Close | QDialogButtonBox::Help);
    connect(buttonBox, &QDialogButtonBox::rejected, dialog, &QDialog::reject);
    connect(buttonBox, &QDialogButtonBox::helpRequested, pageContainer, &PageContainer::help);
    layout->addWidget(buttonBox);

    dialog->setLayout(layout);

    if (ModernStyle::isActive()) {
        WindowFrame::addTitleBar(dialog);
    }
    dialog->restoreGeometry(QByteArray::fromBase64(APPLICATION->settings()->get("DataPackDownloadGeometry").toByteArray()));

    dialog->setAttribute(Qt::WA_DeleteOnClose);

    connect(dialog, &QDialog::finished, this,
            [dialog] { APPLICATION->settings()->set("DataPackDownloadGeometry", dialog->saveGeometry().toBase64()); });

    dialog->open();
}

void WorldListPage::on_actionReset_Icon_triggered()
{
    for (const auto& index : getSelectedWorlds()) {
        m_worlds->resetIcon(index.row());
    }
    worldChanged();
}

QModelIndex WorldListPage::getSelectedWorld()
{
    const auto selected = getSelectedWorlds();
    return selected.size() == 1 ? selected.first() : QModelIndex();
}

QModelIndexList WorldListPage::getSelectedWorlds()
{
    auto* proxy = dynamic_cast<QSortFilterProxyModel*>(m_ui->worldTreeView->model());
    QModelIndexList result;
    for (const auto& index : m_ui->worldTreeView->selectionModel()->selectedRows()) {
        result.append(proxy->mapToSource(index));
    }
    return result;
}

void WorldListPage::on_actionCopy_Seed_triggered()
{
    QModelIndex index = getSelectedWorld();

    if (!index.isValid()) {
        return;
    }
    int64_t seed = m_worlds->data(index, WorldList::SeedRole).toLongLong();
    APPLICATION->clipboard()->setText(QString::number(seed));
}

void WorldListPage::populateWorldToolsMenu()
{
    m_worldToolsMenu->clear();
    const QVariantMap tools = Json::toMap(APPLICATION->settings()->get("WorldTools").toString());

    if (tools.isEmpty()) {
        auto* noToolsAction = m_worldToolsMenu->addAction(tr("No Tools Added"));
        noToolsAction->setEnabled(false);
        m_worldToolsMenu->addSeparator();
        auto* settingsAction = m_worldToolsMenu->addAction(tr("Open Settings"));
        connect(settingsAction, &QAction::triggered, this, [] { APPLICATION->ShowGlobalSettings(nullptr, "external-tools"); });
    } else {
        for (auto it = tools.constBegin(); it != tools.constEnd(); ++it) {
            if (ASSERT_NEVER(it.key().isEmpty())) {
                continue;
            }
            auto* action = m_worldToolsMenu->addAction(it.key());
            connect(action, &QAction::triggered, this,
                    [this, name = it.key(), command = it.value().toString()] { launchWorldTool(name, command); });
        }
    }

    m_ui->actionWorldTools->setEnabled(getSelectedWorld().isValid());
}

void WorldListPage::launchWorldTool(const QString& name, const QString& command)
{
    const QModelIndex index = getSelectedWorld();
    if (!index.isValid()) {
        return;
    }

    if (!worldSafetyNagQuestion(name)) {
        return;
    }

    const auto folderPath = m_worlds->data(index, WorldList::FolderRole).toString();
    QProcessEnvironment vars;
    vars.insert("WORLD_PATH", folderPath);

    auto args = Commandline::process(command, vars);
    if (args.isEmpty()) {
        QMessageBox::warning(this->parentWidget(), tr("Invalid command"), tr("The tool command is empty."));
        return;
    }

    const auto program = args.takeFirst();
    auto* process = new QProcess(this);
    process->setWorkingDirectory(folderPath);
    process->start(program, args);
    if (!process->waitForStarted()) {
        QMessageBox::warning(this->parentWidget(), tr("Tool failed to start!"),
                             tr("The tool could not be started.\nError: %1").arg(process->errorString()));
        process->deleteLater();
    }
}

void WorldListPage::worldChanged()
{
    QModelIndex index = getSelectedWorld();
    bool enable = index.isValid();
    m_ui->actionCopy_Seed->setEnabled(enable);
    m_ui->actionRemove->setEnabled(m_ui->worldTreeView->selectionModel()->hasSelection());
    m_ui->actionCopy->setEnabled(enable);
    m_ui->actionRename->setEnabled(enable);
    m_ui->actionData_Packs->setEnabled(enable);
    m_ui->actionWorldTools->setEnabled(enable);
    const auto selected = getSelectedWorlds();
    const bool anyHasIcon = std::ranges::any_of(selected, [](const auto& world) { return !world.data(WorldList::IconFileRole).isNull(); });
    m_ui->actionReset_Icon->setEnabled(anyHasIcon);

    auto supportsJoin = (m_inst != nullptr) && m_inst->traits().contains("feature:is_quick_play_singleplayer");
    m_ui->actionJoin->setEnabled(enable && supportsJoin);
    m_ui->actionJoin->setVisible(supportsJoin);
    updatePanel();
    updateSummary();

    if (!supportsJoin) {
        m_ui->toolBar->removeAction(m_ui->actionJoin);
    }
}

void WorldListPage::on_actionAdd_triggered()
{
    auto list = GuiUtil::browseForFiles(displayName(), tr("Select a Minecraft world zip"), tr("Minecraft World Zip File") + " (*.zip)",
                                        QString(), this->parentWidget());
    if (list.empty()) {
        return;
    }

    m_worlds->stopWatching();
    for (const auto& filename : list) {
        auto task = m_worlds->createInstallWorldTask(QFileInfo(filename));
        if (!task) {
            continue;
        }
        ProgressDialog dialog(this);
        dialog.execWithTask(std::move(task));
    }
    m_worlds->startWatching();
}

bool WorldListPage::isWorldSafe(QModelIndex /*unused*/)
{
    return !m_inst->isRunning();
}

bool WorldListPage::worldSafetyNagQuestion(const QString& actionType)
{
    if (!isWorldSafe(getSelectedWorld())) {
        auto result = QMessageBox::question(
            this, actionType, tr("Changing a world while Minecraft is running is potentially unsafe.\nDo you wish to proceed?"));
        if (result == QMessageBox::No) {
            return false;
        }
    }
    return true;
}

void WorldListPage::on_actionCopy_triggered()
{
    QModelIndex index = getSelectedWorld();
    if (!index.isValid()) {
        return;
    }

    if (!worldSafetyNagQuestion(tr("Copy World"))) {
        return;
    }

    const auto world = m_worlds->allWorlds().at(index.row());

    bool ok = false;
    QString name =
        QInputDialog::getText(this, tr("World name"), tr("Enter a new name for the copy."), QLineEdit::Normal, world.name(), &ok);

    if (!ok || name.isEmpty()) {
        return;
    }

    auto task = m_worlds->createCopyWorldTask(index.row(), name);
    if (!task) {
        return;
    }

    m_worlds->stopWatching();

    ProgressDialog dialog(this);
    dialog.execWithTask(std::move(task));

    m_worlds->startWatching();
}

void WorldListPage::on_actionRename_triggered()
{
    QModelIndex index = getSelectedWorld();
    if (!index.isValid()) {
        return;
    }

    if (!worldSafetyNagQuestion(tr("Rename World"))) {
        return;
    }

    auto worldVariant = m_worlds->data(index, WorldList::ObjectRole);
    auto* world = static_cast<World*>(worldVariant.value<void*>());

    bool ok = false;
    QString name = QInputDialog::getText(this, tr("World name"), tr("Enter a new world name."), QLineEdit::Normal, world->name(), &ok);

    if (ok && name.length() > 0) {
        world->rename(name);
    }
}

void WorldListPage::on_actionRefresh_triggered()
{
    m_worlds->update();
}

void WorldListPage::on_actionJoin_triggered()
{
    QModelIndex index = getSelectedWorld();
    if (!index.isValid()) {
        return;
    }
    auto worldVariant = m_worlds->data(index, WorldList::ObjectRole);
    auto* world = static_cast<World*>(worldVariant.value<void*>());
    APPLICATION->launch(m_inst, LaunchMode::Normal, std::make_shared<MinecraftTarget>(MinecraftTarget::parse(world->folderName(), true)));
}
