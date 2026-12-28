// SPDX-FileCopyrightText: 2023 flowln <flowlnlnln@gmail.com>
//
// SPDX-License-Identifier: GPL-3.0-only AND Apache-2.0
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (C) 2022 Sefa Eyeoglu <contact@scrumplex.net>
 *  Copyright (C) 2023 TheKodeToad <TheKodeToad@proton.me>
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

#include "ResourcePage.h"
#include "modplatform/ModIndex.h"
#include "ui_ResourcePage.h"

#include <StringUtils.h>
#include <QDesktopServices>
#include <QKeyEvent>
#include <QLabel>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QSplitter>
#include <algorithm>
#include <utility>

#include "Markdown.h"

#include "Application.h"
#include "Json.h"
#include "ui/dialogs/ResourceDownloadDialog.h"
#include "ui/modern/Glyphs.h"
#include "ui/pages/modplatform/ResourceModel.h"
#include "ui/pages/modplatform/VersionList.h"
#include "ui/widgets/ProjectItem.h"

#include "BuildConfig.h"
#include "net/ApiRequest.h"
#include "net/NetJob.h"

namespace ResourceDownload {

namespace {
QString versionText(const ModPlatform::IndexedVersion& version, const QVariant& installedVersion)
{
    auto text = version.version;
    if (version.versionType.isValid()) {
        text += QString(" [%1]").arg(version.versionType.toString());
    }
    if (version.fileId == installedVersion) {
        text += ResourcePage::tr(" [installed]", "Mod version select");
    }
    if (version.isCurrentlySelected) {
        text += ResourcePage::tr(" [selected]", "Mod version select");
    }
    return text;
}

/// Both names without what they have in common at the end, like the loader and the version of the game
std::pair<QString, QString> differentParts(const QString& a, const QString& b)
{
    qsizetype common = 0;
    qsizetype cut = 0;
    while (common < std::min(a.size(), b.size()) - 1 && a[a.size() - 1 - common] == b[b.size() - 1 - common]) {
        ++common;
        if (const QChar c = a[a.size() - common]; c == '-' || c == '+') {
            cut = common;
        }
    }
    return cut == a.size() || cut == b.size() ? std::pair{ a, b } : std::pair{ a.chopped(cut), b.chopped(cut) };
}

/// Shows where it can be dragged
class GripHandle : public QSplitterHandle {
   public:
    explicit GripHandle(QSplitter* parent) : QSplitterHandle(Qt::Vertical, parent) { setAttribute(Qt::WA_Hover); }

   protected:
    void paintEvent([[maybe_unused]] QPaintEvent* event) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        QColor color = palette().color(QPalette::Text);
        color.setAlphaF(underMouse() ? 0.5F : 0.2F);
        painter.setPen(Qt::NoPen);
        painter.setBrush(color);
        painter.drawRoundedRect(QRectF((width() - 36) / 2.0, (height() - 3) / 2.0, 36, 3), 1.5, 1.5);
    }
};

class GripSplitter : public QSplitter {
   public:
    explicit GripSplitter(QWidget* parent) : QSplitter(Qt::Vertical, parent) {}

   protected:
    QSplitterHandle* createHandle() override { return new GripHandle(this); }
};
}  // namespace

ResourcePage::ResourcePage(ResourceDownloadDialog* parent,
                           BaseInstance& baseInstance,
                           ResourceDescriptor desc,
                           ResourceProviderData provider)
    : QWidget(parent)
    , m_baseInstance(baseInstance)
    , m_ui(new Ui::ResourcePage)
    , m_parentDialog(parent)
    , m_fetchProgress(this, false)
    , m_desc(std::move(desc))
    , m_provider(std::move(provider))
{
    m_ui->setupUi(this);

    m_ui->versionSelectionBox->view()->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_ui->versionSelectionBox->view()->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);

    m_searchTimer.setTimerType(Qt::TimerType::CoarseTimer);
    m_searchTimer.setSingleShot(true);

    connect(&m_searchTimer, &QTimer::timeout, this, &ResourcePage::triggerSearch);

    connect(m_ui->searchEdit, &QLineEdit::textEdited, this, [this] {
        if (m_searchTimer.isActive()) {
            m_searchTimer.stop();
        }
        m_searchTimer.start(350);
    });

    // hide progress bar to prevent weird artifact
    m_fetchProgress.hide();
    m_fetchProgress.hideIfInactive(true);
    m_fetchProgress.setFixedHeight(24);
    m_fetchProgress.progressFormat("");

    m_ui->verticalLayout->insertWidget(1, &m_fetchProgress);

    auto* delegate = new ProjectItemDelegate(this);
    m_ui->packView->setItemDelegate(delegate);
    m_ui->packView->installEventFilter(this);
    m_ui->packView->viewport()->installEventFilter(this);

    connect(m_ui->packDescription, &QTextBrowser::anchorClicked, this, &ResourcePage::openUrl);

    connect(m_ui->packView, &QAbstractItemView::doubleClicked, this, &ResourcePage::onResourceToggle);
    connect(delegate, &ProjectItemDelegate::checkboxClicked, this, &ResourcePage::onResourceToggle);
}

ResourcePage::~ResourcePage()
{
    if (m_changelogJob) {
        m_changelogJob->disconnect(this);
        if (m_changelogJob->isRunning()) {
            m_changelogJob->abort();
        }
    }
    delete m_ui;
    delete m_model;
}

void ResourcePage::retranslate()
{
    m_ui->retranslateUi(this);
}

void ResourcePage::openedImpl()
{
    if (!supportsFiltering()) {
        m_ui->resourceFilterButton->setVisible(false);
        m_ui->filterWidget->hide();
    }

    //: String in the search bar of the mod downloading dialog
    m_ui->searchEdit->setPlaceholderText(tr("Search for %1...").arg(resourcesString()));
    m_ui->resourceSelectionButton->setText(tr("Select %1 for download").arg(resourceString()));

    auto currentPack = getCurrentPack();
    bool hasSelectedPack = currentPack && currentPack->versionsLoaded;

    if (m_ui->packView->currentIndex().isValid()) {
        versionListUpdated(m_ui->packView->currentIndex());
    }
    if (!m_suppressInitialSearch && !hasSelectedPack) {
        triggerSearch();
    } else {
        m_suppressInitialSearch = false;
    }
    updateSelectionButton();
    m_ui->searchEdit->setFocus();
}

void ResourcePage::setSuppressInitialSearch(bool suppress)
{
    m_suppressInitialSearch = suppress;
}

auto ResourcePage::eventFilter(QObject* watched, QEvent* event) -> bool
{
    if (event->type() == QEvent::KeyPress) {
        auto* keyEvent = static_cast<QKeyEvent*>(event);
        if (watched == m_ui->packView && keyEvent->key() == Qt::Key_Return) {  // stop the event from going to the confirm button
            onResourceToggle(m_ui->packView->currentIndex());
            keyEvent->accept();
            return true;
        }
    } else if (watched == m_ui->packView->viewport() && event->type() == QEvent::MouseButtonPress) {
        auto* mouseEvent = static_cast<QMouseEvent*>(event);

        if (mouseEvent->button() == Qt::MiddleButton) {
            onResourceToggle(m_ui->packView->indexAt(mouseEvent->pos()));
            return true;
        }
    }

    return QWidget::eventFilter(watched, event);
}

QString ResourcePage::getSearchTerm() const
{
    return m_ui->searchEdit->text();
}

void ResourcePage::setSearchTerm(const QString& term)
{
    m_ui->searchEdit->setText(term);
}

void ResourcePage::addSortings()
{
    Q_ASSERT(m_model);

    auto sorts = m_model->getSortingMethods();
    std::ranges::sort(sorts, [](const auto& l, const auto& r) { return l.index < r.index; });

    for (auto&& sorting : sorts) {
        m_ui->sortByBox->addItem(sorting.readableName, QVariant(sorting.index));
    }
}

bool ResourcePage::setCurrentPack(ModPlatform::IndexedPack::Ptr pack)
{
    QVariant v;
    v.setValue(pack);
    return m_model->setData(m_ui->packView->currentIndex(), v, Qt::UserRole);
}

ModPlatform::IndexedPack::Ptr ResourcePage::getCurrentPack() const
{
    return m_model->data(m_ui->packView->currentIndex(), Qt::UserRole).value<ModPlatform::IndexedPack::Ptr>();
}

void ResourcePage::updateUi(const QModelIndex& index)
{
    if (index != m_ui->packView->currentIndex()) {
        return;
    }

    auto currentPack = getCurrentPack();
    if (!currentPack) {
        m_ui->packDescription->setHtml({});
        m_ui->packDescription->flush();
        return;
    }
    QString text = "";
    QString name = currentPack->name;

    if (currentPack->websiteUrl.isEmpty()) {
        text = name;
    } else {
        text = "<a href=\"" + currentPack->websiteUrl + "\">" + name + "</a>";
    }

    if (!currentPack->authors.empty()) {
        auto authorToStr = [](ModPlatform::ModpackAuthor& author) -> QString {
            if (author.url.isEmpty()) {
                return author.name;
            }
            return QString("<a href=\"%1\">%2</a>").arg(author.url, author.name);
        };
        QStringList authorStrs;
        for (auto& author : currentPack->authors) {
            authorStrs.push_back(authorToStr(author));
        }
        text += "<br>" + tr(" by ") + authorStrs.join(", ");
    }

    if (currentPack->extraDataLoaded) {
        if (currentPack->extraData.status == "archived") {
            text += "<br><br>" + tr("<b>This project has been archived. It will not receive any further updates unless the author decides "
                                    "to unarchive the project.</b>");
        }

        if (!currentPack->extraData.donate.isEmpty()) {
            text += "<br><br>" + tr("Donate information: ");
            auto donateToStr = [](ModPlatform::DonationData& donate) -> QString {
                return QString("<a href=\"%1\">%2</a>").arg(donate.url, donate.platform);
            };
            QStringList donates;
            for (auto& donate : currentPack->extraData.donate) {
                donates.append(donateToStr(donate));
            }
            text += donates.join(", ");
        }

        if (!currentPack->extraData.issuesUrl.isEmpty() || !currentPack->extraData.sourceUrl.isEmpty() ||
            !currentPack->extraData.wikiUrl.isEmpty() || !currentPack->extraData.discordUrl.isEmpty()) {
            text += "<br><br>" + tr("External links:") + "<br>";
        }

        if (!currentPack->extraData.issuesUrl.isEmpty()) {
            text += "- " + tr("Issues: <a href=%1>%1</a>").arg(currentPack->extraData.issuesUrl) + "<br>";
        }
        if (!currentPack->extraData.wikiUrl.isEmpty()) {
            text += "- " + tr("Wiki: <a href=%1>%1</a>").arg(currentPack->extraData.wikiUrl) + "<br>";
        }
        if (!currentPack->extraData.sourceUrl.isEmpty()) {
            text += "- " + tr("Source code: <a href=%1>%1</a>").arg(currentPack->extraData.sourceUrl) + "<br>";
        }
        if (!currentPack->extraData.discordUrl.isEmpty()) {
            text += "- " + tr("Discord: <a href=%1>%1</a>").arg(currentPack->extraData.discordUrl) + "<br>";
        }
    }

    text += "<hr>";

    m_ui->packDescription->setHtml(StringUtils::htmlListPatch(
        text + (currentPack->extraData.body.isEmpty() ? currentPack->description : markdownToHTML(currentPack->extraData.body))));
    m_ui->packDescription->flush();

    refreshVersionComboBox();
    if (currentPack) {
        restoreSelectedVersion(currentPack);
    }
}

void ResourcePage::updateSelectionButton()
{
    if (!isOpened || m_selectedVersionIndex < 0) {
        m_ui->resourceSelectionButton->setEnabled(false);
        m_ui->resourceSelectionButton->setText(tr("Cannot select invalid version :("));
        return;
    }

    m_ui->resourceSelectionButton->setEnabled(true);
    if (auto currentPack = getCurrentPack(); currentPack) {
        if (currentPack->versionsLoaded && currentPack->versions.empty()) {
            m_ui->resourceSelectionButton->setEnabled(false);
            m_ui->resourceSelectionButton->setText(tr("Cannot select invalid version :("));
            qWarning() << tr("No version available for the selected pack");
        } else if (!currentPack->isVersionSelected(m_selectedVersionIndex)) {
            m_ui->resourceSelectionButton->setText(tr("Select %1 for download").arg(resourceString()));
        } else {
            m_ui->resourceSelectionButton->setText(tr("Deselect %1 for download").arg(resourceString()));
        }
    } else {
        qWarning() << "Tried to update the selected button but there is not a pack selected";
        m_ui->resourceSelectionButton->setEnabled(false);
        m_ui->resourceSelectionButton->setText(tr("Cannot select invalid version :("));
    }
}

void ResourcePage::refreshVersionComboBox()
{
    if (!isOpened) {
        return;
    }

    auto currentPack = getCurrentPack();
    if (!currentPack || !currentPack->versionsLoaded) {
        return;
    }

    auto installedVersion = m_model->getInstalledPackVersion(currentPack);

    for (int i = 0; i < m_ui->versionSelectionBox->count(); i++) {
        int versionIndex = m_ui->versionSelectionBox->itemData(i).toInt();
        if (versionIndex < 0 || versionIndex >= currentPack->versions.size()) {
            continue;
        }

        auto& version = currentPack->versions[versionIndex];

        m_ui->versionSelectionBox->setItemText(i, versionText(version, installedVersion));
    }
}

void ResourcePage::restoreSelectedVersion(const ModPlatform::IndexedPack::Ptr& currentPack)
{
    int selectedVersionIndex = -1;
    for (int i = 0; i < currentPack->versions.size(); i++) {
        if (currentPack->versions[i].isCurrentlySelected) {
            selectedVersionIndex = i;
            break;
        }
    }

    if (selectedVersionIndex >= 0) {
        for (int i = 0; i < m_ui->versionSelectionBox->count(); i++) {
            if (m_ui->versionSelectionBox->itemData(i).toInt() == selectedVersionIndex) {
                m_ui->versionSelectionBox->blockSignals(true);
                m_ui->versionSelectionBox->setCurrentIndex(i);
                m_selectedVersionIndex = selectedVersionIndex;
                m_ui->versionSelectionBox->blockSignals(false);
                break;
            }
        }
    }
}

void ResourcePage::versionListUpdated(const QModelIndex& index)
{
    if (index == m_ui->packView->currentIndex()) {
        auto currentPack = getCurrentPack();

        m_ui->versionSelectionBox->blockSignals(true);
        m_ui->versionSelectionBox->clear();
        m_ui->versionSelectionBox->blockSignals(false);

        if (currentPack) {
            bool versionChosen = false;
            const auto releaseTypesSetting = APPLICATION->settings()->get("ModUpdateReleaseTypes");
            const auto releaseTypes = ModPlatform::IndexedVersionType::fromStringList(Json::toStringList(releaseTypesSetting.toString()));

            auto installedVersion = m_model->getInstalledPackVersion(currentPack);

            for (int i = 0; i < currentPack->versions.size(); i++) {
                auto& version = currentPack->versions[i];
                if (!m_model->checkVersionFilters(version)) {
                    continue;
                }

                m_ui->versionSelectionBox->addItem(versionText(version, installedVersion), QVariant(i));

                if (versionChosen) {
                    continue;
                }

                const bool preferred =
                    releaseTypes.empty() || std::ranges::any_of(releaseTypes, [&version](ModPlatform::IndexedVersionType type) {
                        return version.versionType == type;
                    });
                if (!preferred) {
                    continue;
                }

                versionChosen = true;
                m_ui->versionSelectionBox->setCurrentIndex(m_ui->versionSelectionBox->count() - 1);
            }

            if (m_projectMode) {
                // nothing changes until another version is chosen
                for (int i = 0; i < m_ui->versionSelectionBox->count(); i++) {
                    const auto& version = currentPack->versions[m_ui->versionSelectionBox->itemData(i).toInt()];
                    if (installedVersion.isValid() && version.fileId == installedVersion) {
                        m_ui->versionSelectionBox->setCurrentIndex(i);
                        break;
                    }
                }
            }

            restoreSelectedVersion(currentPack);
        }
        if (m_ui->versionSelectionBox->count() == 0) {
            m_ui->versionSelectionBox->addItem(tr("No valid version found."), QVariant(-1));
            m_ui->resourceSelectionButton->setText(tr("Cannot select invalid version :("));
        }

        m_selectedVersionIndex = m_ui->versionSelectionBox->currentData().toInt();
        updateVersionPanels();

        if (m_enableQueue.contains(index.row())) {
            m_enableQueue.remove(index.row());
            onResourceToggle(index);
        } else {
            updateSelectionButton();
        }
    } else if (m_enableQueue.contains(index.row())) {
        m_enableQueue.remove(index.row());
        onResourceToggle(index);
    }
}

void ResourcePage::onSelectionChanged(QModelIndex curr, [[maybe_unused]] QModelIndex prev)
{
    if (!curr.isValid()) {
        return;
    }

    auto currentPack = getCurrentPack();

    bool requestLoad = false;
    if (!currentPack || !currentPack->versionsLoaded) {
        m_ui->resourceSelectionButton->setText(tr("Loading versions..."));
        m_ui->resourceSelectionButton->setEnabled(false);

        requestLoad = true;
    } else {
        versionListUpdated(curr);
    }

    if (currentPack && !currentPack->extraDataLoaded) {
        requestLoad = true;
    }

    // we are already requesting this
    if (m_enableQueue.contains(curr.row())) {
        requestLoad = false;
    }

    if (requestLoad) {
        m_model->loadEntry(curr);
    }

    updateUi(curr);
}

void ResourcePage::onVersionSelectionChanged(int index)
{
    m_selectedVersionIndex = m_ui->versionSelectionBox->itemData(index).toInt();

    if (auto currentPack = getCurrentPack(); currentPack && currentPack->isAnyVersionSelected()) {
        if (m_selectedVersionIndex >= 0 && m_selectedVersionIndex < currentPack->versions.size()) {
            auto& newVersion = currentPack->versions[m_selectedVersionIndex];
            removeResourceFromDialog(currentPack->name);
            addResourceToDialog(currentPack, newVersion);
        }
    }

    updateSelectionButton();
    refreshVersionComboBox();
}

void ResourcePage::addResourceToDialog(ModPlatform::IndexedPack::Ptr pack, ModPlatform::IndexedVersion& version)
{
    m_parentDialog->addResource(pack, version);
}

void ResourcePage::removeResourceFromDialog(const QString& packName)
{
    m_parentDialog->removeResource(packName);
}

void ResourcePage::addResourceToPage(ModPlatform::IndexedPack::Ptr pack,
                                     ModPlatform::IndexedVersion& ver,
                                     ResourceFolderModel* baseModel,
                                     QString downloadReason,
                                     QString dependentOn)
{
    bool isIndexed = m_desc.isIndexed && !APPLICATION->settings()->get("ModMetadataDisabled").toBool();
    m_model->addPack(std::move(pack), ver, baseModel, isIndexed, std::move(downloadReason), std::move(dependentOn));
}

void ResourcePage::modelReset()
{
    m_enableQueue.clear();
}

void ResourcePage::removeResourceFromPage(const QString& name)
{
    m_model->removePack(name);
}

void ResourcePage::onResourceSelected()
{
    if (m_selectedVersionIndex < 0) {
        return;
    }

    auto currentPack = getCurrentPack();
    if (!currentPack || !currentPack->versionsLoaded || currentPack->versions.size() <= m_selectedVersionIndex) {
        return;
    }

    auto& version = currentPack->versions[m_selectedVersionIndex];
    Q_ASSERT(!version.downloadUrl.isNull());
    if (version.isCurrentlySelected) {
        removeResourceFromDialog(currentPack->name);
    } else {
        addResourceToDialog(currentPack, version);
    }

    // Save the modified pack (and prevent warning in release build)
    [[maybe_unused]] bool set = setCurrentPack(currentPack);
    Q_ASSERT(set);

    updateSelectionButton();
    refreshVersionComboBox();

    /* Force redraw on the resource list when the selection changes */
    m_ui->packView->repaint();
}

void ResourcePage::onResourceToggle(const QModelIndex& index)
{
    if (!index.isValid()) {
        return;
    }
    const bool isSelected = index == m_ui->packView->currentIndex();
    auto pack = m_model->data(index, Qt::UserRole).value<ModPlatform::IndexedPack::Ptr>();

    if (pack->versionsLoaded) {
        if (pack->isAnyVersionSelected()) {
            removeResourceFromDialog(pack->name);
        } else {
            auto version = std::find_if(pack->versions.begin(), pack->versions.end(), [this](const ModPlatform::IndexedVersion& version) {
                return m_model->checkVersionFilters(version);
            });

            if (version == pack->versions.end()) {
                auto* errorMessage = new QMessageBox(
                    QMessageBox::Warning, tr("No versions available"),
                    tr("No versions for '%1' are available.\nThe author likely blocked third-party launchers.").arg(pack->name),
                    QMessageBox::Ok, this);

                errorMessage->open();
            } else {
                addResourceToDialog(pack, *version);
            }
        }

        if (isSelected) {
            updateSelectionButton();
            refreshVersionComboBox();
        }

        // force update
        QVariant variant;
        variant.setValue(pack);
        m_model->setData(index, variant, Qt::UserRole);
    } else {
        // the model is just 1 dimensional so this is fine
        m_enableQueue.insert(index.row());

        // we can't be sure that this hasn't already been requested...
        // but this does the job well enough and there's not much point preventing edgecases
        if (!isSelected) {
            m_model->loadEntry(index);
        }
    }
}

void ResourcePage::openUrl(QUrl url)
{
    if (url.scheme().isEmpty()) {
        QString query = url.query(QUrl::FullyDecoded);

        if (query.startsWith("remoteUrl=")) {
            // attempt to resolve url from warning page
            query.remove(0, 10);
            url = QUrl::fromPercentEncoding(query.toUtf8());  // double decoding is necessary
        }
    }
    // do not allow other url schemes for security reasons
    if (!(url.scheme() == "http" || url.scheme() == "https")) {
        qWarning() << "Unsupported scheme" << url.scheme();
        return;
    }

    // open in the user's web browser
    QDesktopServices::openUrl(url);
}

void ResourcePage::openProject(const QVariant& projectID)
{
    m_projectMode = true;

    m_ui->sortByBox->hide();
    m_ui->searchEdit->hide();
    if (!supportsFiltering()) {
        m_ui->resourceFilterButton->hide();
    }
    m_ui->packView->hide();
    m_ui->resourceSelectionButton->hide();

    auto* buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);

    auto* okBtn = buttonBox->button(QDialogButtonBox::Ok);
    okBtn->setDefault(true);
    okBtn->setAutoDefault(true);
    okBtn->setText(tr("Reinstall"));
    m_installButton = okBtn;
    okBtn->setShortcut(tr("Ctrl+Return"));
    okBtn->setEnabled(false);

    auto* cancelBtn = buttonBox->button(QDialogButtonBox::Cancel);
    cancelBtn->setDefault(false);
    cancelBtn->setAutoDefault(false);
    cancelBtn->setText(tr("Cancel"));

    connect(okBtn, &QPushButton::clicked, this, [this] {
        onResourceSelected();
        m_parentDialog->accept();
    });

    connect(cancelBtn, &QPushButton::clicked, m_parentDialog, &ResourceDownloadDialog::reject);
    m_projectButtons = buttonBox;

    createVersionPanels();
    connect(m_ui->versionSelectionBox, &QComboBox::currentIndexChanged, this, &ResourcePage::updateVersionPanels);

    auto jump = [this] {
        if (m_model->rowCount({}) > 0) {
            m_ui->packView->setCurrentIndex(m_model->index(0));
            return;
        }
        m_ui->packDescription->setText(tr("The resource was not found"));
    };

    m_ui->searchEdit->setText("#" + projectID.toString());
    triggerSearch();

    if (m_model->hasActiveSearchJob()) {
        connect(m_model->activeSearchJob().get(), &Task::finished, this, jump);
    } else {
        jump();
    }
}

void ResourcePage::createVersionPanels()
{
    m_ui->label->hide();
    m_ui->versionSelectionBox->hide();

    // changelog
    m_changelogPanel = new QWidget(this);
    QFont titleFont = font();
    titleFont.setPointSizeF(titleFont.pointSizeF() * 1.12);
    titleFont.setWeight(QFont::DemiBold);
    auto* changelogTitle = new QLabel(tr("What changes"), m_changelogPanel);
    changelogTitle->setFont(titleFont);
    m_changelogVersions = new QLabel(m_changelogPanel);
    m_changelogVersions->setTextFormat(Qt::RichText);
    m_changelogVersions->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    // long names must not widen the window
    m_changelogVersions->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    m_changelog = new ProjectDescriptionPage(m_changelogPanel);
    m_changelog->setOpenLinks(false);
    m_changelog->setMetaEntry(metaEntryBase());
    connect(m_changelog, &QTextBrowser::anchorClicked, this, &ResourcePage::openUrl);
    auto* changelogLayout = new QVBoxLayout(m_changelogPanel);
    changelogLayout->setContentsMargins(0, 0, 0, 0);
    auto* changelogHeader = new QHBoxLayout();
    changelogHeader->setContentsMargins(2, 2, 2, 2);
    changelogHeader->setSpacing(12);
    changelogHeader->addWidget(changelogTitle);
    changelogHeader->addWidget(m_changelogVersions, 1);
    changelogLayout->addLayout(changelogHeader);
    changelogLayout->addWidget(m_changelog, 1);
    m_changelogPanel->hide();

    m_changelogTimer.setSingleShot(true);
    m_changelogTimer.setInterval(150);
    connect(&m_changelogTimer, &QTimer::timeout, this, &ResourcePage::loadChangelog);

    auto* texts = new GripSplitter(this);
    texts->setChildrenCollapsible(false);
    texts->addWidget(m_ui->packDescription);
    texts->addWidget(m_changelogPanel);
    texts->setStretchFactor(0, 20);
    texts->setStretchFactor(1, 27);

    // versions
    auto* versionsPanel = new QFrame(this);
    versionsPanel->setObjectName(QStringLiteral("versionsPanel"));
    auto* versionsTitle = new QLabel(tr("Versions"), versionsPanel);
    versionsTitle->setFont(titleFont);
    m_versionList = new VersionList(
        m_ui->versionSelectionBox,
        [this](int number) -> const ModPlatform::IndexedVersion* {
            const auto pack = getCurrentPack();
            return pack && number >= 0 && number < pack->versions.size() ? &pack->versions.at(number) : nullptr;
        },
        versionsPanel);
    m_versionList->setObjectName(QStringLiteral("versionList"));
    m_ui->resourceFilterButton->setText(QLatin1Char(' ') + tr("Filters"));
    m_ui->resourceFilterButton->setIconSize({ 15, 15 });
    // it would look like the button that installs
    m_ui->resourceFilterButton->setAutoDefault(false);
    m_ui->resourceFilterButton->setIcon(
        Glyphs::pixmap(QStringLiteral("sliders"), 15, palette().color(QPalette::ButtonText), devicePixelRatioF()));
    auto* versionsHeader = new QHBoxLayout();
    versionsHeader->setContentsMargins(8, 0, 0, 0);
    versionsHeader->addWidget(versionsTitle, 1);
    versionsHeader->addWidget(m_ui->resourceFilterButton);
    auto* versionsLayout = new QVBoxLayout(versionsPanel);
    versionsLayout->setContentsMargins(8, 8, 8, 8);
    versionsLayout->addLayout(versionsHeader);
    versionsLayout->addWidget(m_versionList, 1);
    versionsPanel->setMinimumWidth(324);

    m_ui->splitter->addWidget(texts);
    m_ui->splitter->addWidget(versionsPanel);
    const int last = m_ui->splitter->count() - 1;
    for (int i = 0; i < last; ++i) {
        m_ui->splitter->setStretchFactor(i, i == last - 1 ? 1 : 0);
    }
    m_ui->splitter->setStretchFactor(last, 0);
    m_versionList->setFocus();
}

void ResourcePage::updateVersionPanels()
{
    if (m_versionList == nullptr) {
        return;
    }
    const auto pack = getCurrentPack();
    const int number = m_ui->versionSelectionBox->currentIndex() >= 0 ? m_ui->versionSelectionBox->currentData().toInt() : -1;
    const bool valid = pack && number >= 0 && number < pack->versions.size();
    const QVariant installed = pack ? m_model->getInstalledPackVersion(pack) : QVariant();
    m_versionList->setInstalledVersion(installed);
    m_installButton->setEnabled(valid);

    const bool different = valid && pack->versions[number].fileId != installed;
    m_installButton->setText(different ? tr("Change version") : tr("Reinstall"));
    m_changelogPanel->setVisible(different);
    m_changelogTimer.stop();
    if (different) {
        const auto& version = pack->versions[number];
        QString change = QStringLiteral("<b>%1</b>").arg(VersionList::shortName(version).toHtmlEscaped());
        for (const auto& other : std::as_const(pack->versions)) {
            if (installed.isValid() && other.fileId == installed) {
                const auto [from, to] = differentParts(VersionList::shortName(other), VersionList::shortName(version));
                change = QStringLiteral("%1 \u2192 <b>%2</b>").arg(from.toHtmlEscaped(), to.toHtmlEscaped());
                break;
            }
        }
        m_changelogVersions->setText(change);
        if (const auto known = m_changelogs.constFind(version.fileId.toString()); known != m_changelogs.constEnd()) {
            showChangelog(known.value());
        } else {
            m_changelog->flush();
            m_changelog->setPlainText(tr("Loading..."));
            m_changelogTimer.start();
        }
    }
}

void ResourcePage::loadChangelog()
{
    const auto pack = getCurrentPack();
    if (!pack || m_selectedVersionIndex < 0 || m_selectedVersionIndex >= pack->versions.size()) {
        return;
    }
    const QString id = pack->versions[m_selectedVersionIndex].fileId.toString();
    const bool modrinth = pack->provider == ModPlatform::ResourceProvider::MODRINTH;
    const QString address =
        modrinth ? QStringLiteral("%1/version/%2").arg(BuildConfig.MODRINTH_PROD_URL, id)
                 : QStringLiteral("%1/mods/%2/files/%3/changelog").arg(BuildConfig.FLAME_BASE_URL, pack->addonId.toString(), id);

    if (m_changelogJob) {
        // what it was going to show is not selected anymore
        m_changelogJob->disconnect(this);
        if (m_changelogJob->isRunning()) {
            m_changelogJob->abort();
        }
    }
    auto job = makeShared<NetJob>("Version changelog", APPLICATION->network());
    job->setAskRetry(false);
    auto [action, response] = Net::ApiRequest::makeByteArray(QUrl(address));
    job->addNetAction(action);
    connect(job.get(), &Task::succeeded, this, [this, id, modrinth, response] {
        const auto answer = QJsonDocument::fromJson(*response).object();
        const QString text = answer[modrinth ? "changelog" : "data"].toString();
        m_changelogs.insert(id, modrinth && !text.isEmpty() ? markdownToHTML(text.toUtf8()) : text);
        showChangelog(m_changelogs.value(id));
    });
    connect(job.get(), &Task::failed, this, [this] { m_changelog->setPlainText(tr("Could not load the changelog.")); });
    m_changelogJob = job;
    job->start();
}

void ResourcePage::showChangelog(const QString& text)
{
    m_changelog->flush();
    if (text.trimmed().isEmpty()) {
        m_changelog->setPlainText(tr("The author did not write a changelog for this version."));
    } else {
        m_changelog->setHtml(StringUtils::htmlListPatch(text));
    }
}

void ResourcePage::reloadCurrentVersions()
{
    auto index = m_ui->packView->currentIndex();
    auto pack = getCurrentPack();
    if (!index.isValid() || !pack) {
        return;
    }

    pack->versionsLoaded = false;
    pack->versions.clear();
    m_model->loadEntry(index);
}
}  // namespace ResourceDownload
