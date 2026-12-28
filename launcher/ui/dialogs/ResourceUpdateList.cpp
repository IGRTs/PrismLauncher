// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#include "ResourceUpdateList.h"

#include <QCheckBox>
#include <QClipboard>
#include <QCryptographicHash>
#include <QGuiApplication>
#include <QHeaderView>
#include <QHelpEvent>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QToolTip>

#include "Application.h"
#include "modplatform/flame/FlameAPI.h"
#include "modplatform/modrinth/ModrinthAPI.h"
#include "net/ApiRequest.h"
#include "net/HttpMetaCache.h"
#include "ui/modern/Glyphs.h"
#include "ui/modern/ModernStyle.h"

namespace {
constexpr int s_rowHeight = 48;
constexpr int s_iconSize = 30;
constexpr int s_checkSize = 18;
constexpr int s_margin = 10;
constexpr int s_badgeSize = 22;
constexpr int s_buttonHeight = 30;

QColor faded(QColor color, qreal alpha)
{
    color.setAlphaF(static_cast<float>(alpha));
    return color;
}

/// Glyphs are opaque, so that the strength comes from the painter
void paintGlyph(QPainter& painter, const QString& name, int size, const QPointF& center, const QColor& color, qreal strength)
{
    painter.save();
    painter.setOpacity(painter.opacity() * strength);
    painter.drawPixmap(center - QPointF(size, size) / 2, Glyphs::pixmap(name, size, color, painter.device()->devicePixelRatioF()));
    painter.restore();
}

QColor typeColor(ModPlatform::IndexedVersionType type)
{
    switch (type.value()) {
        case ModPlatform::IndexedVersionType::Release:
            return { 74, 200, 120 };
        case ModPlatform::IndexedVersionType::Beta:
            return { 240, 160, 80 };
        case ModPlatform::IndexedVersionType::Alpha:
            return ModernStyle::Danger;
        default:
            return { 150, 150, 150 };
    }
}
}  // namespace

ResourceUpdateList::ResourceUpdateList(QWidget* parent) : QTreeWidget(parent)
{
    setColumnCount(ColumnCount);
    setHeaderLabels({ QString(), tr("Current version"), tr("New version"), tr("Changelog") });
    setRootIsDecorated(false);
    setIndentation(0);
    setUniformRowHeights(true);
    setSelectionMode(QAbstractItemView::NoSelection);
    setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setMouseTracking(true);

    header()->setSectionsMovable(false);
    header()->setSectionsClickable(false);
    header()->setStretchLastSection(false);
    header()->setMinimumSectionSize(20);
    header()->setSectionResizeMode(QHeaderView::Fixed);
    header()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    header()->setFixedHeight(40);

    m_checkAll = new QCheckBox(tr("Project"), header());
    m_checkAll->move(s_margin, (header()->height() - m_checkAll->sizeHint().height()) / 2);
    m_checkAll->setToolTip(tr("Select all or none"));
    connect(m_checkAll, &QCheckBox::clicked, this, [this] {
        const bool checked = checkedCount() < count();
        QList<QTreeWidgetItem*> items;
        for (int i = 0; i < topLevelItemCount(); ++i) {
            items << topLevelItem(i);
        }
        setChecked(items, checked);
    });
}

ResourceUpdateList::~ResourceUpdateList()
{
    for (const auto& job : std::as_const(m_jobs)) {
        job->disconnect(this);
        if (job->isRunning()) {
            job->abort();
        }
    }
}

void ResourceUpdateList::append(const CheckUpdateTask::Update& update, const QStringList& requiredBy, Resource* installed)
{
    const int number = count();
    m_entries.append({ update, requiredBy, {}, false });

    auto* item = new QTreeWidgetItem(this);
    item->setText(ProjectColumn, update.name);
    item->setData(ProjectColumn, Qt::UserRole, number);
    item->setSizeHint(ProjectColumn, { 0, s_rowHeight });
    item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable);
    item->setCheckState(ProjectColumn, update.enabled ? Qt::Checked : Qt::Unchecked);
    // for screen readers, because everything is painted here
    item->setText(OldVersionColumn, update.oldVersion);
    item->setText(NewVersionColumn, update.newVersion);

    QStringList details{ update.name, ModPlatform::ProviderCapabilities::readableName(update.provider) };
    if (!requiredBy.isEmpty()) {
        details << tr("Required by: %1").arg(requiredBy.join(", "));
    }
    if (!update.enabled) {
        details << (installed != nullptr ? tr("This resource is disabled.") : tr("Not selected, as it may be already installed."));
    }
    item->setToolTip(ProjectColumn, details.join('\n'));
    item->setToolTip(OldVersionColumn, update.oldVersion);
    QString newVersion = update.newVersion;
    if (update.newVersionType.has_value() && update.newVersionType->isValid()) {
        newVersion += QStringLiteral(" (%1)").arg(update.newVersionType->toString());
    }
    item->setToolTip(NewVersionColumn, newVersion);

    if (installed != nullptr) {
        const auto useInstalled = [this, number, resource = QPointer(installed)] {
            if (resource != nullptr) {
                setIcon(number, resource->icon({ 2 * s_iconSize, 2 * s_iconSize }), false);
            }
        };
        useInstalled();
        if (m_entries.at(number).icon.isNull()) {
            connect(installed, &Resource::iconChanged, this, useInstalled);
            installed->loadIcon();
        }
    }
}

void ResourceUpdateList::finish()
{
    sortItems(ProjectColumn, Qt::AscendingOrder);
    updateCheckAll();
    loadIcons(ModPlatform::ResourceProvider::MODRINTH);
    loadIcons(ModPlatform::ResourceProvider::FLAME);
}

int ResourceUpdateList::entryOf(const QTreeWidgetItem* item) const
{
    return item != nullptr ? item->data(ProjectColumn, Qt::UserRole).toInt() : -1;
}

int ResourceUpdateList::checkedCount() const
{
    int result = 0;
    for (int i = 0; i < topLevelItemCount(); ++i) {
        result += topLevelItem(i)->checkState(ProjectColumn) == Qt::Checked ? 1 : 0;
    }
    return result;
}

QList<ResourceDownloadTask::Ptr> ResourceUpdateList::checkedTasks() const
{
    QList<ResourceDownloadTask::Ptr> result;
    for (int i = 0; i < topLevelItemCount(); ++i) {
        if (topLevelItem(i)->checkState(ProjectColumn) == Qt::Checked) {
            result << m_entries.at(entryOf(topLevelItem(i))).update.download;
        }
    }
    return result;
}

bool ResourceUpdateList::hasDependencies() const
{
    return std::ranges::any_of(m_entries, [](const Entry& entry) { return !entry.requiredBy.isEmpty(); });
}

void ResourceUpdateList::toggleDependencies()
{
    QList<QTreeWidgetItem*> items;
    bool allChecked = true;
    for (int i = 0; i < topLevelItemCount(); ++i) {
        auto* item = topLevelItem(i);
        if (!m_entries.at(entryOf(item)).requiredBy.isEmpty()) {
            items << item;
            allChecked = allChecked && item->checkState(ProjectColumn) == Qt::Checked;
        }
    }
    setChecked(items, !allChecked);
}

void ResourceUpdateList::setChecked(const QList<QTreeWidgetItem*>& items, bool checked)
{
    for (auto* item : items) {
        item->setCheckState(ProjectColumn, checked ? Qt::Checked : Qt::Unchecked);
    }
    updateCheckAll();
    viewport()->update();
    emit checkedChanged();
}

void ResourceUpdateList::updateCheckAll()
{
    const int checked = checkedCount();
    m_checkAll->setCheckState(checked == 0 ? Qt::Unchecked : (checked == count() ? Qt::Checked : Qt::PartiallyChecked));
}

void ResourceUpdateList::setViewed(int number)
{
    m_viewed = number;
    viewport()->update();
}

void ResourceUpdateList::updateColumns()
{
    const int total = viewport()->width();
    const int button = qMax(fontMetrics().horizontalAdvance(tr("View")) + 2 * 14 + 16 + 6 + s_margin,
                            header()->sectionSizeHint(ChangelogColumn) + s_margin);
    // the versions get narrower while the changelog is being shown
    const int version = qBound(120, (total - button) * 27 / 100, 260);
    header()->resizeSection(ProjectColumn, total - button - 2 * version);
    header()->resizeSection(OldVersionColumn, version);
    header()->resizeSection(NewVersionColumn, version);
    header()->resizeSection(ChangelogColumn, button);
}

void ResourceUpdateList::resizeEvent(QResizeEvent* event)
{
    QTreeWidget::resizeEvent(event);
    updateColumns();
}

QRect ResourceUpdateList::buttonRect(const QRect& cell) const
{
    return { cell.left(), cell.center().y() - (s_buttonHeight / 2) + 1, fontMetrics().horizontalAdvance(tr("View")) + 2 * 14 + 16 + 6,
             s_buttonHeight };
}

bool ResourceUpdateList::isOverButton(const QPoint& position) const
{
    const QModelIndex index = indexAt(position);
    return index.isValid() && index.column() == ChangelogColumn && buttonRect(visualRect(index)).contains(position);
}

void ResourceUpdateList::mouseMoveEvent(QMouseEvent* event)
{
    m_mouse = event->position().toPoint();
    viewport()->update();
}

void ResourceUpdateList::mousePressEvent(QMouseEvent* event)
{
    const QPoint position = event->position().toPoint();
    auto* item = itemAt(position);
    if (item == nullptr || event->button() != Qt::LeftButton) {
        return;
    }
    setCurrentItem(item);
    if (isOverButton(position)) {
        const int number = entryOf(item);
        emit viewRequested(number == m_viewed ? -1 : number);
    } else {
        // the whole line works as the check box
        setChecked({ item }, item->checkState(ProjectColumn) != Qt::Checked);
    }
}

void ResourceUpdateList::keyPressEvent(QKeyEvent* event)
{
    auto* item = currentItem();
    if (item != nullptr && event->key() == Qt::Key_Space) {
        setChecked({ item }, item->checkState(ProjectColumn) != Qt::Checked);
    } else if (item != nullptr && event->key() == Qt::Key_Right) {
        emit viewRequested(entryOf(item));
    } else if (event->key() == Qt::Key_Left) {
        emit viewRequested(-1);
    } else if (item != nullptr && event->matches(QKeySequence::Copy)) {
        const auto& update = m_entries.at(entryOf(item)).update;
        QGuiApplication::clipboard()->setText(QStringLiteral("%1: %2 -> %3").arg(update.name, update.oldVersion, update.newVersion));
    } else {
        QTreeWidget::keyPressEvent(event);
    }
}

bool ResourceUpdateList::viewportEvent(QEvent* event)
{
    if (event->type() == QEvent::Leave) {
        m_mouse = { -1, -1 };
        viewport()->update();
    }
    return QTreeWidget::viewportEvent(event);
}

void ResourceUpdateList::drawRow(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    const auto* item = itemFromIndex(index);
    const int number = entryOf(item);
    const Entry& entry = m_entries.at(number);
    const QColor text = palette().color(QPalette::Text);
    const auto state = item->checkState(ProjectColumn);
    const auto cell = [&](Column column) {
        return QRect(columnViewportPosition(column), option.rect.top(), columnWidth(column), option.rect.height());
    };

    painter->save();
    painter->setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    painter->setFont(font());

    const bool focused = hasFocus() && item == currentItem() && window()->testAttribute(Qt::WA_KeyboardFocusChange);
    if (focused || number == m_viewed || option.rect.contains(m_mouse)) {
        painter->setPen(Qt::NoPen);
        painter->setBrush(faded(text, number == m_viewed ? 0.07 : 0.04));
        painter->drawRoundedRect(QRectF(option.rect).adjusted(0, 1, 0, -2), 10, 10);
    }
    if (indexBelow(index).isValid()) {
        painter->fillRect(QRectF(option.rect.left() + s_margin, option.rect.bottom(), option.rect.width() - 2 * s_margin, 1),
                          faded(text, 0.06));
    }

    // what is not going to be updated stands out less
    const qreal strength = state == Qt::Checked ? 1 : 0.5;
    paintProject(*painter, cell(ProjectColumn), entry, state);

    painter->setOpacity(strength);
    const QRect oldCell = cell(OldVersionColumn);
    constexpr int arrowSpace = 34;
    const QRect oldText = oldCell.adjusted(8, 0, -arrowSpace, 0);
    painter->setPen(faded(text, 0.65));
    painter->drawText(oldText, Qt::AlignLeft | Qt::AlignVCenter,
                      painter->fontMetrics().elidedText(entry.update.oldVersion, Qt::ElideRight, oldText.width()));
    paintGlyph(*painter, "arrow-right", 16, QPointF(oldCell.right() - arrowSpace / 2.0, oldCell.center().y() + 0.5), text, 0.5);
    paintNewVersion(*painter, cell(NewVersionColumn), entry);

    painter->setOpacity(1);
    paintButton(*painter, cell(ChangelogColumn), buttonRect(cell(ChangelogColumn)).contains(m_mouse), number == m_viewed);
    painter->restore();
}

void ResourceUpdateList::paintProject(QPainter& painter, const QRect& cell, const Entry& entry, Qt::CheckState state) const
{
    const QColor text = palette().color(QPalette::Text);

    QStyleOptionViewItem check;
    check.initFrom(this);
    check.rect = QRect(cell.left() + s_margin, cell.center().y() - (s_checkSize / 2) + 1, s_checkSize, s_checkSize);
    check.features = QStyleOptionViewItem::HasCheckIndicator;
    check.state = QStyle::State_Enabled | (state == Qt::Checked ? QStyle::State_On : QStyle::State_Off);
    style()->drawPrimitive(QStyle::PE_IndicatorItemViewItemCheck, &check, &painter, this);

    painter.setOpacity(state == Qt::Checked ? 1 : 0.5);
    const QRectF icon(check.rect.right() + 13, cell.center().y() - s_iconSize / 2.0 + 0.5, s_iconSize, s_iconSize);
    painter.save();
    QPainterPath corners;
    corners.addRoundedRect(icon, 7, 7);
    if (entry.icon.isNull()) {
        painter.fillPath(corners, faded(text, 0.07));
        paintGlyph(painter, "box", 17, icon.center(), text, 0.45);
    } else {
        painter.setClipPath(corners);
        const QSizeF size = QSizeF(entry.icon.size()).scaled(icon.size(), Qt::KeepAspectRatio);
        painter.drawPixmap(QRectF(icon.center() - QPointF(size.width(), size.height()) / 2, size), entry.icon, entry.icon.rect());
    }
    painter.restore();

    QFont nameFont = font();
    nameFont.setWeight(QFont::DemiBold);
    painter.setFont(nameFont);
    painter.setPen(text);
    QRectF rest(icon.right() + 11, cell.top(), cell.right() - icon.right() - 11 - 8, cell.height());
    const QString name = painter.fontMetrics().elidedText(entry.update.name, Qt::ElideRight, qFloor(rest.width()));
    painter.drawText(rest, Qt::AlignLeft | Qt::AlignVCenter, name);
    rest.setLeft(rest.left() + painter.fontMetrics().horizontalAdvance(name) + 9);

    painter.setFont(font());
    if (!entry.requiredBy.isEmpty() && rest.width() > 50) {
        painter.setPen(faded(text, 0.5));
        const QString reason = tr("Required by: %1").arg(entry.requiredBy.join(", "));
        painter.drawText(rest, Qt::AlignLeft | Qt::AlignVCenter,
                         painter.fontMetrics().elidedText(reason, Qt::ElideRight, qFloor(rest.width())));
    }
}

void ResourceUpdateList::paintNewVersion(QPainter& painter, const QRect& cell, const Entry& entry) const
{
    QRectF rest = QRectF(cell).adjusted(4, 0, -8, 0);
    const auto type = entry.update.newVersionType;
    if (type.has_value() && type->isValid()) {
        const QRectF badge(rest.left(), cell.center().y() - s_badgeSize / 2.0 + 0.5, s_badgeSize, s_badgeSize);
        const QColor color = typeColor(*type);
        painter.setPen(Qt::NoPen);
        painter.setBrush(faded(color, 0.2));
        painter.drawEllipse(badge);
        QFont letter = font();
        letter.setWeight(QFont::Bold);
        letter.setPointSizeF(letter.pointSizeF() * 0.88);
        painter.setFont(letter);
        painter.setPen(color);
        painter.drawText(badge, Qt::AlignCenter, type->toString().left(1));
        rest.setLeft(badge.right() + 8);
    }
    painter.setFont(font());
    painter.setPen(palette().color(QPalette::Text));
    painter.drawText(rest, Qt::AlignLeft | Qt::AlignVCenter,
                     painter.fontMetrics().elidedText(entry.update.newVersion, Qt::ElideRight, qFloor(rest.width())));
}

void ResourceUpdateList::paintButton(QPainter& painter, const QRect& cell, bool hovered, bool viewed) const
{
    const QColor text = palette().color(QPalette::Text);
    const QRectF button = buttonRect(cell);
    painter.setPen(Qt::NoPen);
    painter.setBrush(faded(text, viewed ? 0.2 : (hovered ? 0.13 : 0.08)));
    painter.drawRoundedRect(button, 9, 9);
    paintGlyph(painter, "panel", 16, QPointF(button.left() + 14 + 8, button.center().y()), text, 0.85);
    painter.setPen(text);
    painter.drawText(button.adjusted(14 + 16 + 6, 0, 0, 0), Qt::AlignLeft | Qt::AlignVCenter, tr("View"));
}

void ResourceUpdateList::setIcon(int number, const QPixmap& icon, bool fromProject)
{
    auto& entry = m_entries[number];
    // the ones of the projects are square, while the ones inside of the files may be anything
    if (icon.isNull() || (entry.hasProjectIcon && !fromProject)) {
        return;
    }
    entry.icon = icon;
    entry.hasProjectIcon = fromProject;
    viewport()->update();
}

void ResourceUpdateList::loadIcons(ModPlatform::ResourceProvider provider)
{
    QStringList ids;
    for (const auto& entry : std::as_const(m_entries)) {
        if (entry.update.provider == provider) {
            ids << entry.update.download->getPack()->addonId.toString();
        }
    }
    if (ids.isEmpty()) {
        return;
    }
    ids.removeDuplicates();

    const bool modrinth = provider == ModPlatform::ResourceProvider::MODRINTH;
    const ResourceAPI& api = modrinth ? static_cast<const ResourceAPI&>(ModrinthAPI::get()) : FlameAPI::get();
    auto [job, response] = api.getProjects(ids);
    connect(job.get(), &Task::succeeded, this, [this, provider, modrinth, response] {
        const auto document = QJsonDocument::fromJson(*response);
        const auto projects = modrinth ? document.array() : document.object()["data"].toArray();
        QHash<QString, QString> addresses;
        for (const auto& value : projects) {
            const auto project = value.toObject();
            const QString address = modrinth ? project["icon_url"].toString() : project["logo"].toObject()["thumbnailUrl"].toString();
            if (!address.isEmpty()) {
                addresses.insert(project["id"].toVariant().toString(), address);
            }
        }
        downloadIcons(provider, addresses);
    });
    m_jobs << job;
    job->start();
}

void ResourceUpdateList::downloadIcons(ModPlatform::ResourceProvider provider, const QHash<QString, QString>& addresses)
{
    NetJob::Ptr job{ new NetJob("Update icons", APPLICATION->network()) };
    // the icons are not important enough to bother
    job->setAskRetry(false);
    for (int i = 0; i < count(); ++i) {
        const auto& update = m_entries.at(i).update;
        const QUrl url(addresses.value(update.download->getPack()->addonId.toString()));
        if (update.provider != provider || url.isEmpty()) {
            continue;
        }
        // the same place as in the pages that download them
        const QString base = provider == ModPlatform::ResourceProvider::MODRINTH ? "ModrinthPacks" : "FlameMods";
        const QString name = QCryptographicHash::hash(url.toEncoded(), QCryptographicHash::Sha1).toHex();
        const auto cached = APPLICATION->metacache()->resolveEntry(base, "logos/" + name);
        const auto action = Net::ApiRequest::makeCached(url, cached);
        connect(action.get(), &Task::succeeded, this, [this, i, path = cached->getFullPath()] {
            QImageReader reader(path);
            // it may not have a suffix, or have the wrong one
            reader.setDecideFormatFromContent(true);
            const QImage image = reader.read();
            if (!image.isNull()) {
                constexpr int size = 2 * s_iconSize;
                const bool smaller = image.width() <= size && image.height() <= size;
                setIcon(i, QPixmap::fromImage(smaller ? image : image.scaled(size, size, Qt::KeepAspectRatio, Qt::SmoothTransformation)),
                        true);
            }
        });
        job->addNetAction(action);
    }
    if (job->size() > 0) {
        m_jobs << job;
        job->start();
    }
}
