#include "ResourceUpdateDialog.h"
#include "Application.h"
#include "ChooseProviderDialog.h"
#include "CustomMessageBox.h"
#include "Json.h"
#include "ProgressDialog.h"
#include "ResourceUpdateList.h"
#include "ScrollMessageBox.h"
#include "StringUtils.h"
#include "minecraft/mod/tasks/GetModDependenciesTask.h"
#include "modplatform/ModIndex.h"
#include "modplatform/flame/FlameAPI.h"
#include "tasks/SequentialTask.h"
#include "ui/widgets/ProjectDescriptionPage.h"

#include "Markdown.h"

#include "tasks/ConcurrentTask.h"

#include "minecraft/MinecraftInstance.h"
#include "minecraft/PackProfile.h"

#include "modplatform/EnsureMetadataTask.h"
#include "modplatform/flame/FlameCheckUpdate.h"
#include "modplatform/modrinth/ModrinthCheckUpdate.h"

#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScreen>
#include <QVBoxLayout>

#include <optional>

namespace {
std::vector<Version> mcVersions(MinecraftInstance* inst)
{
    return { inst->getPackProfile()->getComponent("net.minecraft")->getVersion() };
}
ModPlatform::ResourceProvider next(ModPlatform::ResourceProvider p)
{
    switch (p) {
        case ModPlatform::ResourceProvider::MODRINTH:
            return ModPlatform::ResourceProvider::FLAME;
        case ModPlatform::ResourceProvider::FLAME:
            return ModPlatform::ResourceProvider::MODRINTH;
    }

    return ModPlatform::ResourceProvider::FLAME;
}

}  // namespace

ResourceUpdateDialog::ResourceUpdateDialog(QWidget* parent,
                                           MinecraftInstance* instance,
                                           ResourceFolderModel* resourceModel,
                                           QList<Resource*>& searchFor,
                                           bool includeDeps,
                                           QSet<ModLoaderType> loadersList,
                                           std::vector<ModPlatform::IndexedVersionType> releaseTypes)
    : QDialog(parent)
    , m_parent(parent)
    , m_resourceModel(resourceModel)
    , m_candidates(searchFor)
    , m_secondTryMetadata(new ConcurrentTask("Second Metadata Search", APPLICATION->settings()->get("NumberOfConcurrentTasks").toInt()))
    , m_instance(instance)
    , m_includeDeps(includeDeps)
    , m_loadersList(std::move(loadersList))
    , m_releaseTypes(std::move(releaseTypes))
{
    setWindowTitle(tr("Confirm resources to update"));
    createWidgets();

    if (m_releaseTypes.empty()) {
        auto settingVal = APPLICATION->settings()->get("ModUpdateReleaseTypes");
        m_releaseTypes = ModPlatform::IndexedVersionType::fromStringList(Json::toStringList(settingVal.toString()));
    }
}

void ResourceUpdateDialog::createWidgets()
{
    setModal(true);
    setSizeGripEnabled(true);

    m_list = new ResourceUpdateList(this);
    connect(m_list, &ResourceUpdateList::checkedChanged, this, &ResourceUpdateDialog::updateSummary);
    connect(m_list, &ResourceUpdateList::viewRequested, this, &ResourceUpdateDialog::showChangelog);

    // changelog, beside the list
    m_changelogPanel = new QWidget(this);
    m_changelogTitle = new QLabel(m_changelogPanel);
    m_changelogTitle->setWordWrap(true);
    m_changelogTitle->setTextFormat(Qt::PlainText);
    QFont titleFont = font();
    titleFont.setPointSizeF(titleFont.pointSizeF() * 1.12);
    titleFont.setWeight(QFont::DemiBold);
    m_changelogTitle->setFont(titleFont);
    m_changelogDetails = new QLabel(m_changelogPanel);
    m_changelogDetails->setWordWrap(true);
    m_changelogDetails->setTextFormat(Qt::PlainText);
    m_changelogDetails->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_changelogDetails->setForegroundRole(QPalette::PlaceholderText);
    m_changelog = new ProjectDescriptionPage(m_changelogPanel);
    m_changelog->setOpenExternalLinks(true);
    auto* hideButton = new QPushButton(tr("Hide"), m_changelogPanel);
    hideButton->setAutoDefault(false);
    connect(hideButton, &QPushButton::clicked, this, [this] { showChangelog(-1); });

    auto* titles = new QVBoxLayout();
    titles->setSpacing(3);
    titles->addWidget(m_changelogTitle);
    titles->addWidget(m_changelogDetails);
    auto* panelHeader = new QHBoxLayout();
    panelHeader->addLayout(titles, 1);
    panelHeader->addWidget(hideButton, 0, Qt::AlignTop);
    auto* panelLayout = new QVBoxLayout(m_changelogPanel);
    panelLayout->setContentsMargins(6, 0, 0, 0);
    panelLayout->setSpacing(10);
    panelLayout->addLayout(panelHeader);
    panelLayout->addWidget(m_changelog, 1);
    m_changelogPanel->hide();

    auto* contents = new QHBoxLayout();
    contents->addWidget(m_list, 13);
    contents->addWidget(m_changelogPanel, 8);

    // actions
    m_dependenciesButton = new QPushButton(tr("Toggle Dependencies"), this);
    m_dependenciesButton->setAutoDefault(false);
    m_dependenciesButton->hide();
    connect(m_dependenciesButton, &QPushButton::clicked, m_list, &ResourceUpdateList::toggleDependencies);
    m_summary = new QLabel(this);
    auto* buttons = new QDialogButtonBox(this);
    m_updateButton = buttons->addButton(tr("Update"), QDialogButtonBox::AcceptRole);
    m_updateButton->setDefault(true);
    buttons->addButton(tr("Cancel"), QDialogButtonBox::RejectRole)->setAutoDefault(false);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    auto* actions = new QHBoxLayout();
    actions->addWidget(m_dependenciesButton);
    actions->addSpacing(6);
    actions->addWidget(m_summary, 1);
    actions->addWidget(buttons);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(new QLabel(tr("You're about to update the following resources:"), this));
    layout->addLayout(contents, 1);
    layout->addLayout(actions);

    const QSize available = screen()->availableSize() * 0.9;
    resize(QSize(1100, 660).boundedTo(available));
    m_list->setFocus();
}

void ResourceUpdateDialog::updateSummary()
{
    const int checked = m_list->checkedCount();
    m_summary->setText(tr("%1 of %2 selected").arg(QString::number(checked), QString::number(m_list->count())));
    m_updateButton->setEnabled(checked > 0);
}

void ResourceUpdateDialog::showChangelog(int number)
{
    m_list->setViewed(number);
    m_changelogPanel->setVisible(number >= 0);
    if (number < 0) {
        return;
    }
    const auto& [update, requiredBy, icon, hasProjectIcon] = m_list->entry(number);
    const bool modrinth = update.provider == ModPlatform::ResourceProvider::MODRINTH;

    m_changelogTitle->setText(update.name);
    QString details = QStringLiteral("%1 \u2192 %2\n%3")
                          .arg(update.oldVersion, update.newVersion, ModPlatform::ProviderCapabilities::readableName(update.provider));
    if (update.newVersionType.has_value() && update.newVersionType->isValid()) {
        details += QStringLiteral(" \u00b7 ") + update.newVersionType->toString();
    }
    if (!requiredBy.isEmpty()) {
        details += '\n' + tr("Required by: %1").arg(requiredBy.join(", "));
    }
    m_changelogDetails->setText(details);

    m_changelog->flush();
    m_changelog->setMetaEntry(modrinth ? "ModrinthPacks" : "FlameMods");
    if (update.changelog.trimmed().isEmpty()) {
        m_changelog->setPlainText(tr("The author did not write a changelog for this version."));
    } else {
        const QString text = modrinth ? markdownToHTML(update.changelog.toUtf8()) : update.changelog;
        m_changelog->setHtml(StringUtils::htmlListPatch(text));
    }
}

void ResourceUpdateDialog::checkCandidates()
{
    // Ensure mods have valid metadata
    auto wentWell = ensureMetadata();
    if (!wentWell) {
        m_aborted = true;
        return;
    }

    // Report failed metadata generation
    if (!m_failedMetadata.empty()) {
        QString text;
        for (const auto& failed : m_failedMetadata) {
            const auto& mod = std::get<0>(failed);
            const auto& reason = std::get<1>(failed);
            text += tr("Mod name: %1<br>File name: %2<br>Reason: %3<br><br>").arg(mod->name(), mod->fileinfo().fileName(), reason);
        }

        ScrollMessageBox messageDialog(m_parent, tr("Metadata generation failed"),
                                       tr("Could not generate metadata for the following resources:<br>"
                                          "Do you wish to proceed without those resources?"),
                                       text);
        messageDialog.setModal(true);
        if (messageDialog.exec() == QDialog::Rejected) {
            m_aborted = true;
            QMetaObject::invokeMethod(this, "reject", Qt::QueuedConnection);
            return;
        }
    }

    auto versions = mcVersions(m_instance);

    SequentialTask checkTask(tr("Checking for updates"));

    if (!m_modrinthToUpdate.empty()) {
        m_modrinthCheckTask.reset(new ModrinthCheckUpdate(m_modrinthToUpdate, versions, m_loadersList, m_resourceModel, m_releaseTypes));
        connect(m_modrinthCheckTask.get(), &CheckUpdateTask::checkFailed, this,
                [this](Resource* resource, const QString& reason, const QUrl& recoverUrl) {
                    m_failedCheckUpdate.append({ resource, reason, recoverUrl });
                });
        checkTask.addTask(m_modrinthCheckTask);
    }

    if (!m_flameToUpdate.empty()) {
        m_flameCheckTask.reset(new FlameCheckUpdate(m_flameToUpdate, versions, m_loadersList, m_resourceModel, m_releaseTypes));
        connect(m_flameCheckTask.get(), &CheckUpdateTask::checkFailed, this,
                [this](Resource* resource, const QString& reason, const QUrl& recoverUrl) {
                    m_failedCheckUpdate.append({ resource, reason, recoverUrl });
                });
        checkTask.addTask(m_flameCheckTask);
    }

    connect(&checkTask, &Task::failed, this,
            [this](const QString& reason) { CustomMessageBox::selectable(this, tr("Error"), reason, QMessageBox::Critical)->exec(); });

    connect(&checkTask, &Task::succeeded, this, [this, &checkTask]() {
        QStringList warnings = checkTask.warnings();
        if (warnings.count()) {
            CustomMessageBox::selectable(this, tr("Warnings"), warnings.join('\n'), QMessageBox::Warning)->exec();
        }
    });

    // Check for updates
    ProgressDialog progressDialog(m_parent);
    progressDialog.showSkipButton();
    progressDialog.setWindowTitle(tr("Checking for updates..."));
    auto ret = progressDialog.execWithTask(&checkTask);

    // If the dialog was skipped / some download error happened
    if (ret == QDialog::DialogCode::Rejected) {
        m_aborted = true;
        QMetaObject::invokeMethod(this, "reject", Qt::QueuedConnection);
        return;
    }

    QList<std::shared_ptr<GetModDependenciesTask::PackDependency>> selectedVers;

    // Add found updates for Modrinth
    if (m_modrinthCheckTask) {
        auto modrinthUpdates = m_modrinthCheckTask->getUpdates();
        for (auto& updatable : modrinthUpdates) {
            qDebug() << QString("Mod %1 has an update available!").arg(updatable.name);

            appendResource(updatable);
        }
        selectedVers.append(m_modrinthCheckTask->getDependencies());
    }

    // Add found updated for Flame
    if (m_flameCheckTask) {
        auto flameUpdates = m_flameCheckTask->getUpdates();
        for (auto& updatable : flameUpdates) {
            qDebug() << QString("Mod %1 has an update available!").arg(updatable.name);

            appendResource(updatable);
        }
        selectedVers.append(m_flameCheckTask->getDependencies());
    }

    // Report failed update checking
    if (!m_failedCheckUpdate.empty()) {
        QString text;
        for (const auto& failed : m_failedCheckUpdate) {
            const auto& mod = std::get<0>(failed);
            const auto& reason = std::get<1>(failed);
            const auto& recoverUrl = std::get<2>(failed);

            qDebug() << mod->name() << "failed to check for updates!";

            text += tr("Mod name: %1").arg(mod->name()) + "<br>";
            if (!reason.isEmpty()) {
                text += tr("Reason: %1").arg(reason) + "<br>";
            }
            if (!recoverUrl.isEmpty()) {
                //: %1 is the link to download it manually
                text += tr("Possible solution: Getting the latest version manually:<br>%1<br>")
                            .arg(QString("<a href='%1'>%1</a>").arg(recoverUrl.toString()));
            }
            text += "<br>";
        }

        ScrollMessageBox messageDialog(m_parent, tr("Failed to check for updates"),
                                       tr("Could not check or get the following resources for updates:<br>"
                                          "Do you wish to proceed without those resources?"),
                                       text, tr("Disable unavailable mods"));
        messageDialog.setModal(true);
        if (messageDialog.exec() == QDialog::Rejected) {
            m_aborted = true;
            QMetaObject::invokeMethod(this, "reject", Qt::QueuedConnection);
            return;
        }

        // Disable unavailable mods
        if (messageDialog.isOptionChecked()) {
            for (const auto& failed : m_failedCheckUpdate) {
                const auto& mod = std::get<0>(failed);
                mod->enable(EnableAction::DISABLE);
            }
        }
    }

    if (m_includeDeps && !APPLICATION->settings()->get("ModDependenciesDisabled").toBool()) {  // dependencies
        auto* modModel = dynamic_cast<ModFolderModel*>(m_resourceModel);

        if (modModel != nullptr) {
            auto depTask = makeShared<GetModDependenciesTask>(m_instance, modModel, selectedVers);

            connect(depTask.get(), &Task::failed, this, [this](const QString& reason) {
                CustomMessageBox::selectable(this, tr("Error"), reason, QMessageBox::Critical)->exec();
            });
            auto weak = depTask.toWeakRef();
            connect(depTask.get(), &Task::succeeded, this, [this, weak]() {
                QStringList warnings;
                if (auto depTask = weak.lock()) {
                    warnings = depTask->warnings();
                }
                if (warnings.count()) {
                    CustomMessageBox::selectable(this, tr("Warnings"), warnings.join('\n') + "\nThe mod may not work correctly without it.",
                                                 QMessageBox::Warning)
                        ->exec();
                }
            });

            ProgressDialog progressDialogDeps(m_parent);
            progressDialogDeps.showSkipButton();
            progressDialogDeps.setWindowTitle(tr("Checking for dependencies..."));
            auto dret = progressDialogDeps.execWithTask(depTask.get());

            // If the dialog was skipped / some download error happened
            if (dret == QDialog::DialogCode::Rejected) {
                m_aborted = true;
                QMetaObject::invokeMethod(this, "reject", Qt::QueuedConnection);
                return;
            }

            auto dependencyExtraInfo = depTask->getExtraInfo();

            for (const auto& dep : depTask->getDependecies()) {
                auto changelog = dep->version.changelog;
                if (dep->pack->provider == ModPlatform::ResourceProvider::FLAME) {
                    changelog = FlameAPI::getModFileChangelog(dep->version.addonId.toInt(), dep->version.fileId.toInt());
                }

                auto [maybeInstalled, requiredByNames, requiredByIds] = dependencyExtraInfo.value(dep->version.addonId.toString());
                auto downloadTask =
                    makeShared<ResourceDownloadTask>(dep->pack, dep->version, m_resourceModel, true, "dependency", requiredByIds.first());
                CheckUpdateTask::Update updatable = {
                    dep->pack->name, dep->version.hash,   tr("Not installed"), dep->version.version, dep->version.versionType,
                    changelog,       dep->pack->provider, downloadTask,        !maybeInstalled
                };

                appendResource(updatable, requiredByNames);
            }
        }
    }

    // If there's no resource to be updated
    if (m_list->isEmpty()) {
        m_noUpdates = true;
    } else {
        m_list->finish();
        m_dependenciesButton->setVisible(m_list->hasDependencies());
        updateSummary();
    }

    if (m_aborted || m_noUpdates) {
        QMetaObject::invokeMethod(this, "reject", Qt::QueuedConnection);
    }
}

// Part 1: Ensure we have a valid metadata
auto ResourceUpdateDialog::ensureMetadata() -> bool
{
    auto indexDir2 = indexDir();

    SequentialTask seq(tr("Looking for metadata"));

    // A better use of data structures here could remove the need for this QHash
    QHash<QString, bool> shouldTryOthers;
    QList<Resource*> modrinthTmp;
    QList<Resource*> flameTmp;

    bool confirmRest = false;
    bool tryOthersRest = false;
    bool skipRest = false;
    ModPlatform::ResourceProvider providerRest = ModPlatform::ResourceProvider::MODRINTH;

    // adds resource to list based on provider
    auto addToTmp = [&modrinthTmp, &flameTmp](Resource* resource, ModPlatform::ResourceProvider p) {
        switch (p) {
            case ModPlatform::ResourceProvider::MODRINTH:
                modrinthTmp.push_back(resource);
                break;
            case ModPlatform::ResourceProvider::FLAME:
                flameTmp.push_back(resource);
                break;
        }
    };

    // ask the user on what provider to seach for the mod first
    for (auto* candidate : m_candidates) {
        if (candidate->status() != ResourceStatus::NoMetadata) {
            onMetadataEnsured(candidate);
            continue;
        }

        if (skipRest) {
            continue;
        }

        if (candidate->type() == ResourceType::FOLDER) {
            continue;
        }

        if (confirmRest) {
            addToTmp(candidate, providerRest);
            shouldTryOthers.insert(candidate->internalId(), tryOthersRest);
            continue;
        }

        ChooseProviderDialog chooser(this);
        chooser.setDescription(tr("The resource '%1' does not have a metadata yet. We need to generate it in order to track relevant "
                                  "information on how to update this mod. "
                                  "To do this, please select a mod provider which we can use to check for updates for this mod.")
                                   .arg(candidate->name()));
        auto confirmed = chooser.exec() == QDialog::DialogCode::Accepted;

        auto response = chooser.getResponse();

        if (response.skip_all) {
            skipRest = true;
        }
        if (response.confirm_all) {
            confirmRest = true;
            providerRest = response.chosen;
            tryOthersRest = response.try_others;
        }

        shouldTryOthers.insert(candidate->internalId(), response.try_others);

        if (confirmed) {
            addToTmp(candidate, response.chosen);
        }
    }

    // prepare task for the modrinth mods
    if (!modrinthTmp.empty()) {
        auto modrinthTask = makeShared<EnsureMetadataTask>(modrinthTmp, indexDir2, ModPlatform::ResourceProvider::MODRINTH);
        connect(modrinthTask.get(), &EnsureMetadataTask::metadataReady, this,
                [this](Resource* candidate) { onMetadataEnsured(candidate); });
        connect(modrinthTask.get(), &EnsureMetadataTask::metadataFailed, this, [this, &shouldTryOthers](Resource* candidate) {
            onMetadataFailed(candidate, shouldTryOthers.find(candidate->internalId()).value(), ModPlatform::ResourceProvider::MODRINTH);
        });
        connect(modrinthTask.get(), &EnsureMetadataTask::failed, this,
                [this](const QString& reason) { CustomMessageBox::selectable(this, tr("Error"), reason, QMessageBox::Critical)->exec(); });

        if (modrinthTask->getHashingTask()) {
            seq.addTask(modrinthTask->getHashingTask());
        }

        seq.addTask(modrinthTask);
    }

    // prepare task for the flame mods
    if (!flameTmp.empty()) {
        auto flameTask = makeShared<EnsureMetadataTask>(flameTmp, indexDir2, ModPlatform::ResourceProvider::FLAME);
        connect(flameTask.get(), &EnsureMetadataTask::metadataReady, this, [this](Resource* candidate) { onMetadataEnsured(candidate); });
        connect(flameTask.get(), &EnsureMetadataTask::metadataFailed, this, [this, &shouldTryOthers](Resource* candidate) {
            onMetadataFailed(candidate, shouldTryOthers.find(candidate->internalId()).value(), ModPlatform::ResourceProvider::FLAME);
        });
        connect(flameTask.get(), &EnsureMetadataTask::failed, this,
                [this](const QString& reason) { CustomMessageBox::selectable(this, tr("Error"), reason, QMessageBox::Critical)->exec(); });

        if (flameTask->getHashingTask()) {
            seq.addTask(flameTask->getHashingTask());
        }

        seq.addTask(flameTask);
    }

    seq.addTask(m_secondTryMetadata);

    // execute all the tasks
    ProgressDialog checkingDialog(m_parent);
    checkingDialog.showSkipButton();
    checkingDialog.setWindowTitle(tr("Generating metadata..."));
    auto retMetadata = checkingDialog.execWithTask(&seq);

    return (retMetadata != QDialog::DialogCode::Rejected);
}

void ResourceUpdateDialog::onMetadataEnsured(Resource* resource)
{
    // When the mod is a folder, for instance
    if (!resource->metadata() || resource->lockUpdate()) {
        return;
    }

    switch (resource->metadata()->provider) {
        case ModPlatform::ResourceProvider::MODRINTH:
            m_modrinthToUpdate.push_back(resource);
            break;
        case ModPlatform::ResourceProvider::FLAME:
            m_flameToUpdate.push_back(resource);
            break;
    }
}

void ResourceUpdateDialog::onMetadataFailed(Resource* resource, bool tryOthers, ModPlatform::ResourceProvider firstChoice)
{
    if (tryOthers) {
        auto indexDir2 = indexDir();

        auto task = makeShared<EnsureMetadataTask>(resource, indexDir2, next(firstChoice));
        connect(task.get(), &EnsureMetadataTask::metadataReady, this, [this](Resource* candidate) { onMetadataEnsured(candidate); });
        connect(task.get(), &EnsureMetadataTask::metadataFailed, this, [this](Resource* candidate) { onMetadataFailed(candidate, false); });
        connect(task.get(), &EnsureMetadataTask::failed, this,
                [this](const QString& reason) { CustomMessageBox::selectable(this, tr("Error"), reason, QMessageBox::Critical)->exec(); });
        if (task->getHashingTask()) {
            auto seq = makeShared<SequentialTask>();
            seq->addTask(task->getHashingTask());
            seq->addTask(task);
            m_secondTryMetadata->addTask(seq);
        } else {
            m_secondTryMetadata->addTask(task);
        }
    } else {
        QString reason{ tr("Couldn't find a valid version on the selected mod provider(s)") };

        m_failedMetadata.append({ resource, reason });
    }
}

void ResourceUpdateDialog::appendResource(const CheckUpdateTask::Update& info, const QStringList& requiredBy)
{
    // resources that were not installed do not have a file with an icon
    Resource* installed = nullptr;
    if (requiredBy.isEmpty()) {
        const auto project = info.download->getPack()->addonId;
        const auto found = std::ranges::find_if(m_candidates, [&info, &project](Resource* resource) {
            return resource->metadata() && resource->metadata()->provider == info.provider && resource->metadata()->projectId == project;
        });
        installed = found != m_candidates.end() ? *found : nullptr;
    }
    m_list->append(info, requiredBy, installed);
}

auto ResourceUpdateDialog::getTasks() const -> QList<ResourceDownloadTask::Ptr>
{
    return m_list->checkedTasks();
}
