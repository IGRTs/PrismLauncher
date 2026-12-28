// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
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

#include "ExternalResourcesPage.h"
#include "ui/dialogs/CustomMessageBox.h"
#include "ui_ExternalResourcesPage.h"

#include "DesktopServices.h"
#include "minecraft/mod/ModFolderModel.h"
#include "minecraft/mod/ResourceFolderModel.h"
#include "settings/Setting.h"
#include "ui/GuiUtil.h"
#include "ui/modern/FlowLayout.h"
#include "ui/modern/GlyphButton.h"
#include "ui/modern/Glyphs.h"
#include "ui/modern/SortBar.h"

#include <QHeaderView>
#include <QKeyEvent>
#include <QMenu>
#include <QStyleOption>
#include <algorithm>

ExternalResourcesPage::ExternalResourcesPage(MinecraftInstance* instance, ResourceFolderModel* model, QWidget* parent)
    : QMainWindow(parent)
    , m_instance(instance)
    , m_ui(new Ui::ExternalResourcesPage)
    , m_model(model)
    , m_filterModel(ResourceFolderModel::createFilterProxyModel(this))
{
    m_ui->setupUi(this);

    // its actions are for the context menu, everything has a button in the page
    m_ui->actionsToolbar->insertSpacer(m_ui->actionViewFolder);
    m_ui->actionsToolbar->hide();

    m_filterModel->setDynamicSortFilter(true);
    m_filterModel->setFilterCaseSensitivity(Qt::CaseInsensitive);
    m_filterModel->setSortCaseSensitivity(Qt::CaseInsensitive);
    m_filterModel->setSourceModel(m_model);
    m_filterModel->setFilterKeyColumn(-1);
    m_ui->treeView->setModel(m_filterModel);

    m_ui->treeView->installEventFilter(this);
    m_ui->treeView->setContextMenuPolicy(Qt::CustomContextMenu);

    // The default function names by Qt are pretty ugly, so let's just connect the actions manually,
    // to make it easier to read :)
    connect(m_ui->actionAddItem, &QAction::triggered, this, &ExternalResourcesPage::addItem);
    connect(m_ui->actionRemoveItem, &QAction::triggered, this, &ExternalResourcesPage::removeItem);
    connect(m_ui->actionEnableItem, &QAction::triggered, this, &ExternalResourcesPage::enableItem);
    connect(m_ui->actionDisableItem, &QAction::triggered, this, &ExternalResourcesPage::disableItem);
    connect(m_ui->actionViewHomepage, &QAction::triggered, this, &ExternalResourcesPage::viewHomepage);
    connect(m_ui->actionViewConfigs, &QAction::triggered, this, &ExternalResourcesPage::viewConfigs);
    connect(m_ui->actionViewFolder, &QAction::triggered, this, &ExternalResourcesPage::viewFolder);

    connect(m_ui->treeView, &QWidget::customContextMenuRequested, this, &ExternalResourcesPage::showContextMenu);
    connect(m_ui->treeView, &QAbstractItemView::activated, this, &ExternalResourcesPage::itemActivated);

    connect(m_ui->actionLockUpdates, &QAction::triggered, this, &ExternalResourcesPage::lockUpdates);
    connect(m_ui->actionUnlockUpdates, &QAction::triggered, this, &ExternalResourcesPage::unlockUpdates);

    createList();
    createActions();
    createPanel();

    auto* selectionModel = m_ui->treeView->selectionModel();
    connect(selectionModel, &QItemSelectionModel::selectionChanged, this, &ExternalResourcesPage::updateCounts);
    connect(model, &ResourceFolderModel::updateFinished, this, &ExternalResourcesPage::updateCounts);
    connect(model, &ResourceFolderModel::parseFinished, this, &ExternalResourcesPage::updateCounts);
    connect(model, &ResourceFolderModel::dataChanged, this, &ExternalResourcesPage::updateCounts);
    updateCounts();

    connect(selectionModel, &QItemSelectionModel::selectionChanged, this, [this] { updateActions(); });
    connect(m_model, &ResourceFolderModel::rowsInserted, this, [this] { updateActions(); });
    connect(m_model, &ResourceFolderModel::rowsRemoved, this, [this] { updateActions(); });
    connect(m_model, &ResourceFolderModel::dataChanged, this, [this] { updateActions(); });

    // many of them can come at once
    m_panelTimer.setSingleShot(true);
    m_panelTimer.setInterval(0);
    connect(&m_panelTimer, &QTimer::timeout, this, &ExternalResourcesPage::updatePanel);
    const auto updateLater = [this] { m_panelTimer.start(); };
    connect(selectionModel, &QItemSelectionModel::selectionChanged, this, updateLater);
    connect(m_filterModel, &QAbstractItemModel::rowsRemoved, this, updateLater);
    connect(m_filterModel, &QAbstractItemModel::modelReset, this, updateLater);
    connect(m_model, &ResourceFolderModel::dataChanged, this, [this](const QModelIndex& topLeft, const QModelIndex& bottomRight) {
        const auto selected = m_ui->treeView->selectionModel()->selectedRows();
        if (std::ranges::any_of(selected, [&](const QModelIndex& index) {
                const int row = m_filterModel->mapToSource(index).row();
                return row >= topLeft.row() && row <= bottomRight.row();
            })) {
            m_panelTimer.start();
        }
    });
    connect(m_model, &ResourceFolderModel::iconChanged, this, [this](int row) {
        m_ui->treeView->viewport()->update();
        if (m_ui->treeView->selectionModel()->isRowSelected(m_filterModel->mapFromSource(m_model->index(row, 0)).row())) {
            m_panelTimer.start();
        }
    });
    updatePanel();

    connect(m_ui->filterEdit, &QLineEdit::textChanged, this, &ExternalResourcesPage::filterTextChanged);
    updateActions();
}

void ExternalResourcesPage::createList()
{
    const bool hasLoaders = qobject_cast<ModFolderModel*>(m_model) != nullptr;
    constexpr int nameColumn = 1;

    auto* cards = new CardDelegate(m_ui->treeView, nameColumn, [this](const QModelIndex& index) { return card(resourceAt(index)); });
    // only the ones of the first column are taken into account
    const auto sourceIndex = [this](const QModelIndex& index) { return m_model->index(m_filterModel->mapToSource(index).row(), 0); };
    connect(cards, &CardDelegate::switchClicked, this,
            [this, sourceIndex](const QModelIndex& index) { m_model->setResourceEnabled({ sourceIndex(index) }, EnableAction::TOGGLE); });
    connect(cards, &CardDelegate::lockClicked, this,
            [this, sourceIndex](const QModelIndex& index) { m_model->setUpdateLock({ sourceIndex(index) }, EnableAction::TOGGLE); });

    const auto option = [](const char* key, const QString& text, SortType type, Qt::SortOrder order) {
        return SortBar::Option{ .key = QString::fromLatin1(key),
                                .text = text,
                                .column = nameColumn,
                                .firstOrder = order,
                                .role = ResourceFolderModel::sortRole(type) };
    };
    QList<SortBar::Option> options{
        option("Name", tr("Name"), SortType::Name, Qt::AscendingOrder),
        option("Date", tr("Date"), SortType::Date, Qt::DescendingOrder),
        option("Size", tr("Size"), SortType::Size, Qt::DescendingOrder),
        option("Enabled", tr("Enabled"), SortType::Enabled, Qt::DescendingOrder),
        option("Locked", tr("Locked"), SortType::Lock, Qt::DescendingOrder),
    };
    if (hasLoaders) {
        options.append(option("Loader", tr("Loader"), SortType::Loaders, Qt::AscendingOrder));
    }
    options.append(option("Source", tr("Source"), SortType::Provider, Qt::AscendingOrder));

    auto* sortBar = new SortBar(m_ui->treeView, m_filterModel, options, m_ui->listPanel);
    m_ui->listLayout->insertWidget(0, sortBar);
    const auto setting = APPLICATION->settings()->getOrRegisterSetting(QStringLiteral("UI/%1_Page/SortBy").arg(m_model->id()), QString());
    sortBar->restoreState(setting->get().toString());
    connect(sortBar, &SortBar::changed, this, [sortBar, setting] { setting->set(sortBar->state()); });
}

void ExternalResourcesPage::createActions()
{
    m_ui->filterEdit->addAction(Glyphs::icon(QStringLiteral("search"), &Glyphs::mutedColor), QLineEdit::LeadingPosition);

    const auto addTop = [this](const QString& glyph, QAction* action, GlyphButton::Kind kind) {
        auto* button = new GlyphButton(glyph, kind, m_ui->centralwidget);
        button->bindAction(action);
        m_ui->topLayout->addWidget(button);
    };
    addTop(QStringLiteral("file"), m_ui->actionAddItem, GlyphButton::Kind::Normal);
    addTop(QStringLiteral("download"), m_ui->actionDownloadItem, GlyphButton::Kind::Primary);

    auto* actions = new QWidget(m_ui->centralwidget);
    m_actionsLayout = new FlowLayout(8, actions);
    addAction(QStringLiteral("refresh"), m_ui->actionUpdateItem, tr("Check for Updates"));
    m_resetButton = addAction(QStringLiteral("undo"), m_ui->actionResetItemMetadata, tr("Reset Data"));
    m_folderButton = addAction(QStringLiteral("folder"), m_ui->actionViewFolder, tr("Open Folder"));
    m_actionsLayout->setFirstTrailing(m_folderButton);
    m_ui->pageLayout->insertWidget(1, actions);
}

GlyphButton* ExternalResourcesPage::addAction(const QString& glyph, QAction* action, const QString& text, QWidget* before)
{
    auto* button = new GlyphButton(glyph, GlyphButton::Kind::Normal, m_actionsLayout->parentWidget());
    button->bindAction(action, text);
    // the most used one is always with its text
    button->setReducible(action != m_ui->actionUpdateItem);
    insertInActions(button, before);
    return button;
}

void ExternalResourcesPage::insertInActions(QWidget* widget, QWidget* before)
{
    const int index = before != nullptr ? m_actionsLayout->indexOf(before) : -1;
    m_actionsLayout->insertWidget(index >= 0 ? index : m_actionsLayout->count(), widget);
}

void ExternalResourcesPage::createPanel()
{
    m_panel = new DetailsPanel(m_ui->centralwidget);

    const auto iconButton = [](const QString& glyph, QAction* action, QWidget* parent, GlyphButton::Kind kind = GlyphButton::Kind::Normal) {
        auto* button = new GlyphButton(glyph, kind, parent);
        button->bindIconAction(action);
        return button;
    };
    const auto textButton = [](const QString& glyph, QAction* action, QWidget* parent, const QString& text = {}) {
        auto* button = new GlyphButton(glyph, GlyphButton::Kind::Normal, parent);
        button->bindAction(action, text);
        button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        button->setCentered(true);
        return button;
    };
    const auto lockButton = [this](QWidget* parent) {
        auto* button = new GlyphButton(QStringLiteral("unlock"), GlyphButton::Kind::Normal, parent);
        connect(button, &QToolButton::clicked, this,
                [this] { (m_ui->actionLockUpdates->isEnabled() ? m_ui->actionLockUpdates : m_ui->actionUnlockUpdates)->trigger(); });
        return button;
    };

    // with a single one
    auto* actions = new QWidget(m_panel);
    auto* row = new QHBoxLayout(actions);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(6);
    m_lockButton = lockButton(actions);
    row->addWidget(textButton(QStringLiteral("swap"), m_ui->actionChangeVersion, actions), 1);
    row->addWidget(m_lockButton);
    row->addWidget(iconButton(QStringLiteral("globe"), m_ui->actionViewHomepage, actions));
    row->addWidget(iconButton(QStringLiteral("delete"), m_ui->actionRemoveItem, actions, GlyphButton::Kind::Danger));
    m_panel->setActions(actions);

    // with more than one
    auto* common = new QWidget(m_panel);
    auto* grid = new QGridLayout(common);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setSpacing(6);
    grid->addWidget(textButton(QStringLiteral("refresh"), m_ui->actionUpdateItem, common, tr("Update the Selected")), 0, 0, 1, 2);
    grid->addWidget(textButton(QStringLiteral("check"), m_ui->actionEnableItem, common), 1, 0);
    grid->addWidget(textButton(QStringLiteral("close"), m_ui->actionDisableItem, common), 1, 1);
    auto* last = new QHBoxLayout();
    last->setSpacing(6);
    m_commonLockButton = lockButton(common);
    m_commonLockButton->setCentered(true);
    m_commonLockButton->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    last->addWidget(m_commonLockButton, 1);
    last->addWidget(iconButton(QStringLiteral("globe"), m_ui->actionViewHomepage, common));
    last->addWidget(iconButton(QStringLiteral("delete"), m_ui->actionRemoveItem, common, GlyphButton::Kind::Danger));
    grid->addLayout(last, 2, 0, 1, 2);
    m_panel->setCommonActions(common);

    m_ui->pageLayout->removeWidget(m_ui->listPanel);
    m_ui->pageLayout->addWidget(new DetailsSplitter(m_ui->listPanel, m_panel, m_ui->centralwidget), 1);
}

ExternalResourcesPage::~ExternalResourcesPage()
{
    delete m_ui;
}

QMenu* ExternalResourcesPage::createPopupMenu()
{
    QMenu* filteredMenu = QMainWindow::createPopupMenu();
    filteredMenu->removeAction(m_ui->actionsToolbar->toggleViewAction());
    return filteredMenu;
}

void ExternalResourcesPage::showContextMenu(const QPoint& pos)
{
    auto* menu = m_ui->actionsToolbar->createContextMenu(this, tr("Context menu"));
    menu->exec(m_ui->treeView->mapToGlobal(pos));
    delete menu;
}

void ExternalResourcesPage::openedImpl()
{
    m_model->startWatching();
}

void ExternalResourcesPage::closedImpl()
{
    m_model->stopWatching();
}

void ExternalResourcesPage::retranslate()
{
    m_ui->retranslateUi(this);
    updateCounts();
}

void ExternalResourcesPage::itemActivated(const QModelIndex& /*unused*/)
{
    auto selection = m_filterModel->mapSelectionToSource(m_ui->treeView->selectionModel()->selection());
    m_model->setResourceEnabled(selection.indexes(), EnableAction::TOGGLE);
}

void ExternalResourcesPage::filterTextChanged(const QString& newContents)
{
    m_viewFilter = newContents;
    m_filterModel->setFilterRegularExpression(m_viewFilter);
    updateCounts();
}

bool ExternalResourcesPage::shouldDisplay() const
{
    return true;
}

bool ExternalResourcesPage::listFilter(QKeyEvent* keyEvent)
{
    switch (keyEvent->key()) {
        case Qt::Key_Delete:
            removeItem();
            return true;
        case Qt::Key_Plus:
            addItem();
            return true;
        default:
            break;
    }
    return QWidget::eventFilter(m_ui->treeView, keyEvent);
}

bool ExternalResourcesPage::eventFilter(QObject* obj, QEvent* ev)
{
    if (ev->type() != QEvent::KeyPress) {
        return QWidget::eventFilter(obj, ev);
    }

    auto* keyEvent = static_cast<QKeyEvent*>(ev);
    if (obj == m_ui->treeView) {
        return listFilter(keyEvent);
    }

    return QWidget::eventFilter(obj, ev);
}

void ExternalResourcesPage::addItem()
{
    auto list = GuiUtil::browseForFiles(
        helpPage(), tr("Select %1", "Select whatever type of files the page contains. Example: 'Loader Mods'").arg(displayName()),
        m_fileSelectionFilter.arg(displayName()), APPLICATION->settings()->get("CentralModsDir").toString(), this->parentWidget());

    if (!list.isEmpty()) {
        for (const auto& filename : list) {
            m_model->installResource(filename);
        }
    }
}

void ExternalResourcesPage::removeItem()
{
    auto selection = m_filterModel->mapSelectionToSource(m_ui->treeView->selectionModel()->selection());

    int count = 0;
    bool folder = false;
    for (auto& i : selection.indexes()) {
        if (i.column() == 0) {
            count++;

            // if a folder is selected, show the confirmation dialog
            if (m_model->at(i.row()).fileinfo().isDir()) {
                folder = true;
            }
        }
    }

    QString text;
    bool multiple = count > 1;

    if (multiple) {
        text = tr("You are about to remove %n items.\n"
                  "These items will be sent to your %1 if possible - if not they will be permanently gone!\n\n"
                  "Are you sure?",
                  "", count)
                   .arg(GuiUtil::trashName());
    } else if (folder) {
        text = tr("You are about to remove the folder \"%1\".\n"
                  "This folder will be sent to your %2 if possible - if not it will be permanently gone!\n\n"
                  "Are you sure?")
                   .arg(m_model->at(selection.indexes().at(0).row()).fileinfo().fileName())
                   .arg(GuiUtil::trashName());
    }

    if (!text.isEmpty()) {
        auto response = CustomMessageBox::selectable(this, tr("Confirm Removal"), text, QMessageBox::Warning,
                                                     QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
                            ->exec();

        if (response != QMessageBox::Yes) {
            return;
        }
    }

    removeItems(selection);
}

void ExternalResourcesPage::removeItems(const QItemSelection& selection)
{
    if (m_instance != nullptr && m_instance->isRunning()) {
        auto response = CustomMessageBox::selectable(this, tr("Confirm Delete"),
                                                     tr("If you remove this resource while the game is running it may crash your game.\n"
                                                        "Are you sure you want to do this?"),
                                                     QMessageBox::Warning, QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
                            ->exec();

        if (response != QMessageBox::Yes) {
            return;
        }
    }
    m_model->deleteResources(selection.indexes());
}

void ExternalResourcesPage::enableItem()
{
    auto selection = m_filterModel->mapSelectionToSource(m_ui->treeView->selectionModel()->selection());
    m_model->setResourceEnabled(selection.indexes(), EnableAction::ENABLE);
}

void ExternalResourcesPage::disableItem()
{
    auto selection = m_filterModel->mapSelectionToSource(m_ui->treeView->selectionModel()->selection());
    m_model->setResourceEnabled(selection.indexes(), EnableAction::DISABLE);
}

void ExternalResourcesPage::viewHomepage()
{
    auto selection = m_filterModel->mapSelectionToSource(m_ui->treeView->selectionModel()->selection()).indexes();
    for (auto* resource : m_model->selectedResources(selection)) {
        auto url = resource->homepage();
        if (!url.isEmpty()) {
            DesktopServices::openUrl(url);
        }
    }
}

void ExternalResourcesPage::viewConfigs()
{
    DesktopServices::openPath(m_instance->instanceConfigFolder(), true);
}

void ExternalResourcesPage::viewFolder()
{
    DesktopServices::openPath(m_model->dir().absolutePath(), true);
}

void ExternalResourcesPage::updateActions()
{
    const bool hasSelection = m_ui->treeView->selectionModel()->hasSelection();
    const QModelIndexList selection = m_filterModel->mapSelectionToSource(m_ui->treeView->selectionModel()->selection()).indexes();
    const QList<Resource*> selectedResources = m_model->selectedResources(selection);
    const bool hasUpdatesUnlocked = hasSelection && std::ranges::any_of(selectedResources, [](Resource* resource) {
                                        return resource->metadata() && !resource->lockUpdate();
                                    });
    const bool hasUpdatesLocked = hasSelection && std::ranges::any_of(selectedResources, [](Resource* resource) {
                                      return resource->metadata() && resource->lockUpdate();
                                  });
    const bool allSelectedUpdatesLocked =
        hasSelection && std::ranges::all_of(selectedResources, [](Resource* resource) { return resource->lockUpdate(); });

    m_ui->actionUpdateItem->setEnabled(!m_model->empty() && !allSelectedUpdatesLocked);
    m_ui->actionResetItemMetadata->setEnabled(hasSelection);

    m_ui->actionChangeVersion->setEnabled(selectedResources.size() == 1 && selectedResources[0]->metadata() != nullptr);

    m_ui->actionRemoveItem->setEnabled(hasSelection);
    m_ui->actionEnableItem->setEnabled(hasSelection);
    m_ui->actionDisableItem->setEnabled(hasSelection);

    m_ui->actionViewHomepage->setEnabled(hasSelection && std::any_of(selectedResources.begin(), selectedResources.end(),
                                                                     [](Resource* resource) { return !resource->homepage().isEmpty(); }));

    m_ui->actionLockUpdates->setEnabled(hasUpdatesUnlocked);
    m_ui->actionUnlockUpdates->setEnabled(hasUpdatesLocked);
    m_ui->actionExportMetadata->setEnabled(!m_model->empty());

    // the same button does both
    const bool canLock = hasUpdatesUnlocked || !hasUpdatesLocked;
    const auto* lockAction = canLock ? m_ui->actionLockUpdates : m_ui->actionUnlockUpdates;
    for (auto* button : { m_lockButton, m_commonLockButton }) {
        button->setEnabled(hasUpdatesUnlocked || hasUpdatesLocked);
        button->setToolTip(lockAction->toolTip());
        button->setAccessibleName(lockAction->text());
    }
    m_lockButton->setGlyph(canLock ? QStringLiteral("unlock") : QStringLiteral("lock"));
    m_commonLockButton->setGlyph(canLock ? QStringLiteral("lock") : QStringLiteral("unlock"));
    m_commonLockButton->setGlyphText(canLock ? tr("Lock") : tr("Unlock"));
}

Resource& ExternalResourcesPage::resourceAt(const QModelIndex& index) const
{
    return m_model->at(m_filterModel->mapToSource(index).row());
}

QIcon ExternalResourcesPage::picture(Resource& resource)
{
    const auto pixmap = resource.icon({ 64, 64 });
    if (pixmap.isNull()) {
        resource.loadIcon();
        return resource.fallbackIcon();
    }
    return { pixmap };
}

QIcon ExternalResourcesPage::sourceIcon(const Resource& resource)
{
    if (!resource.metadata()) {
        return Glyphs::icon(QStringLiteral("file"), &Glyphs::mutedColor);
    }
    return QIcon::fromTheme(resource.metadata()->provider == ModPlatform::ResourceProvider::MODRINTH ? "modrinth" : "flame");
}

CardDelegate::Card ExternalResourcesPage::card(Resource& resource) const
{
    CardDelegate::Card result;
    result.icon = picture(resource);
    result.title = resource.name();
    const QString date = QLocale().toString(resource.dateTimeChanged().date(), QLocale::ShortFormat);
    const QString version = resource.version();
    // without it there is only a placeholder
    const bool hasVersion = !version.isEmpty() && (resource.metadata() || version != QObject::tr("Unknown"));
    result.details = hasVersion ? version + QStringLiteral(" · ") + date : date;
    result.marks.append({ .icon = sourceIcon(resource),
                          .text = resource.metadata() ? tr("Downloaded from %1").arg(resource.provider()) : tr("Added from a file") });
    if (resource.isSymLinkUnder(m_model->instDirPath())) {
        result.marks.append({ .icon = QIcon::fromTheme("status-linked"),
                              .text = tr("Linked from %1").arg(QDir::toNativeSeparators(resource.fileinfo().canonicalFilePath())) });
    }
    result.toolTip = resource.internalId();
    if (APPLICATION->settings()->get("ShowModIncompat").toBool() && resource.hasIssues()) {
        result.warning = true;
        result.toolTip += QLatin1Char('\n') + resource.issues().join(QLatin1Char('\n'));
    }
    if (resource.type() != ResourceType::FOLDER && resource.type() != ResourceType::UNKNOWN) {
        result.enabled = resource.enabled();
    }
    if (resource.metadata()) {
        result.locked = resource.lockUpdate();
    }
    return result;
}

DetailsPanel::Details ExternalResourcesPage::details(Resource& resource) const
{
    DetailsPanel::Details result;
    result.icon = picture(resource);
    result.title = resource.name();
    if (resource.metadata() || resource.version() != QObject::tr("Unknown")) {
        result.subtitle = resource.version();
    }
    if (resource.metadata() && resource.metadata()->releaseType.isValid()) {
        result.versionType = resource.metadata()->releaseType;
    }
    if (APPLICATION->settings()->get("ShowModIncompat").toBool() && resource.hasIssues()) {
        result.notice = resource.issues().join(QLatin1Char('\n')).toHtmlEscaped().replace(QLatin1Char('\n'), QStringLiteral("<br>"));
        result.noticeIsWarning = true;
    } else if (resource.lockUpdate()) {
        result.notice = tr("Stays in this version when everything is updated");
    }
    result.facts = {
        { tr("File"), DetailsPanel::breakable(resource.fileinfo().fileName()) },
        { tr("Size"), resource.sizeStr().toHtmlEscaped() },
        { tr("Updated on"), QLocale().toString(resource.dateTimeChanged(), QLocale::ShortFormat).toHtmlEscaped() },
        { tr("Source"), resource.metadata() ? resource.provider().toHtmlEscaped() : tr("Local file") },
    };
    return result;
}

void ExternalResourcesPage::updatePanel()
{
    const auto selected = m_ui->treeView->selectionModel()->selectedRows();
    if (selected.isEmpty()) {
        m_panel->showMessage(tr("Select an item to see more about it"));
    } else if (selected.size() == 1) {
        m_panel->showDetails(details(resourceAt(selected.first())));
    } else {
        QList<std::pair<QIcon, QString>> items;
        for (const auto& index : selected) {
            auto& resource = resourceAt(index);
            items.append({ picture(resource), resource.name() });
        }
        m_panel->showSeveral(tr("%n items selected", "", static_cast<int>(selected.size())), items);
    }
}

void ExternalResourcesPage::lockUpdates()
{
    auto selection = m_filterModel->mapSelectionToSource(m_ui->treeView->selectionModel()->selection());
    m_model->setUpdateLock(selection.indexes(), EnableAction::ENABLE);
    updateActions();
}

void ExternalResourcesPage::unlockUpdates()
{
    auto selection = m_filterModel->mapSelectionToSource(m_ui->treeView->selectionModel()->selection());
    m_model->setUpdateLock(selection.indexes(), EnableAction::DISABLE);
    updateActions();
}

void ExternalResourcesPage::updateCounts()
{
    const auto previous = m_summary;
    const auto resources = m_model->allResources();
    const auto enabledCount = std::ranges::count_if(resources, [](Resource* res) { return res->enabled(); });

    if (const auto selected = m_ui->treeView->selectionModel()->selectedRows().size(); selected > 1) {
        m_summary = tr("%n items selected", "", static_cast<int>(selected));
    } else if (!m_filterModel->filterRegularExpression().pattern().isEmpty()) {
        m_summary = tr("%n search results", "", m_filterModel->rowCount());
    } else {
        m_summary = tr("%n installed", "", static_cast<int>(resources.count()));
        if (resources.count() != enabledCount) {
            m_summary += QStringLiteral(", ") + tr("%n enabled", "", static_cast<int>(enabledCount));
        }
    }
    if (m_summary != previous && m_container != nullptr) {
        m_container->refreshHeader();
    }
}
