// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#include "SkinPanel.h"

#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QInputDialog>
#include <QLabel>
#include <QMenu>
#include <QMimeData>
#include <QMimeDatabase>
#include <QPainter>
#include <QPainterPath>
#include <QScrollArea>
#include <QToolButton>

#include "AccountButton.h"
#include "Application.h"
#include "FileSystem.h"
#include "Glyphs.h"
#include "ModernButton.h"
#include "ModernStyle.h"
#include "SkinRender.h"
#include "WindowFrame.h"
#include "minecraft/auth/AccountList.h"
#include "minecraft/skins/SkinList.h"
#include "net/NetJob.h"
#include "net/Request.h"
#include "settings/SettingsObject.h"
#include "ui/dialogs/CustomMessageBox.h"
#include "ui/dialogs/skins/SkinActions.h"

namespace {
constexpr int s_margin = 16;
constexpr int s_buttonSize = 38;
constexpr int s_tileSize = 61;
constexpr int s_tileSpacing = 8;
constexpr int s_columns = 3;
constexpr qreal s_tileRadius = 12;
}  // namespace

/// The skin that is being shown, standing on the floor
class SkinStage : public QWidget {
   public:
    explicit SkinStage(QWidget* parent) : QWidget(parent)
    {
        setFixedHeight(262);
        // the window can be moved from here
        setAttribute(Qt::WA_TransparentForMouseEvents);
    }

    void setSkin(const QImage& texture, bool slimArms)
    {
        if (texture.cacheKey() != m_texture.cacheKey() || slimArms != m_slimArms) {
            m_texture = texture;
            m_slimArms = slimArms;
            m_player = {};
        }
        update();
    }

    /// @param notice shown when the skin is not in use
    void setNotice(const QString& notice)
    {
        m_notice = notice;
        update();
    }

   protected:
    void paintEvent([[maybe_unused]] QPaintEvent* event) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const qreal center = width() / 2.0;

        if (m_texture.isNull()) {
            constexpr int size = 72;
            painter.drawPixmap(QPointF(center - size / 2.0, (height() - size) / 2.0),
                               Glyphs::pixmap("user", size, ModernStyle::white(0.18), devicePixelRatioF()));
            return;
        }
        if (!m_notice.isEmpty()) {
            QPen dashes(ModernStyle::Pending, 2, Qt::CustomDashLine, Qt::FlatCap);
            dashes.setDashPattern({ 3, 2.5 });
            painter.setPen(dashes);
            painter.setBrush(Qt::NoBrush);
            painter.drawEllipse(QRectF(center - 73, height() - 36, 146, 30));
        }

        // shadow
        painter.save();
        painter.translate(center, height() - 20.5);
        painter.scale(1, 23.0 / 130);
        QRadialGradient shadow(0, 0, 65);
        shadow.setColorAt(0, ModernStyle::black(0.6));
        shadow.setColorAt(1, ModernStyle::black(0));
        painter.setPen(Qt::NoPen);
        painter.setBrush(shadow);
        painter.drawEllipse(QPointF(), 65, 65);
        painter.restore();

        constexpr int playerHeight = 212;
        if (m_player.isNull() || m_player.devicePixelRatio() != devicePixelRatioF()) {
            m_player = SkinRender::player(m_texture, m_slimArms, playerHeight, devicePixelRatioF());
        }
        painter.drawPixmap(QPointF(center - m_player.deviceIndependentSize().width() / 2, height() - 20 - playerHeight), m_player);

        if (!m_notice.isEmpty()) {
            constexpr int dot = 7;
            QFont noticeFont = font();
            noticeFont.setWeight(QFont::Medium);
            painter.setFont(noticeFont);
            const int textWidth = painter.fontMetrics().horizontalAdvance(m_notice);
            const qreal chipWidth = 11 + dot + 7 + textWidth + 12;
            const QRectF chip(center - chipWidth / 2, 0, chipWidth, 25);
            painter.setPen(Qt::NoPen);
            painter.setBrush(QColor(67, 52, 31));
            painter.drawRoundedRect(chip, 9, 9);
            painter.setBrush(ModernStyle::Pending);
            painter.drawEllipse(QRectF(chip.left() + 11, chip.center().y() - dot / 2.0, dot, dot));
            painter.setPen(QColor(245, 198, 126));
            painter.drawText(chip.adjusted(11 + dot + 7, 0, 0, 0), Qt::AlignLeft | Qt::AlignVCenter, m_notice);
        }
    }

   private:
    QImage m_texture;
    QPixmap m_player;
    QString m_notice;
    bool m_slimArms = false;
};

/// A skin from the waist up or, without a texture, the place to add another one
class SkinTile : public QToolButton {
   public:
    SkinTile(const QString& skin, const QImage& texture, bool slimArms, QWidget* parent)
        : QToolButton(parent), m_skin(skin), m_texture(texture), m_slimArms(slimArms)
    {
        setAttribute(Qt::WA_Hover);
        setFocusPolicy(Qt::TabFocus);
        setFixedSize(s_tileSize, s_tileSize);
    }

    QString skin() const { return m_skin; }

    void setState(bool shown, bool used, bool slimArms)
    {
        m_shown = shown;
        m_used = used;
        if (m_slimArms != slimArms) {
            m_slimArms = slimArms;
            m_player = {};
        }
        update();
    }

   protected:
    void paintEvent([[maybe_unused]] QPaintEvent* event) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const QRectF tile(rect());
        const bool hovered = underMouse() || isDown();

        if (m_texture.isNull()) {
            constexpr int size = 19;
            QPen dashes(ModernStyle::white(hovered ? 0.45 : 0.26), 1.5, Qt::CustomDashLine, Qt::FlatCap);
            dashes.setDashPattern({ 3, 2.5 });
            painter.setPen(dashes);
            painter.setBrush(ModernStyle::white(hovered ? ModernStyle::ToneRest : 0));
            painter.drawRoundedRect(tile.adjusted(0.75, 0.75, -0.75, -0.75), s_tileRadius, s_tileRadius);
            painter.drawPixmap(tile.center() - QPointF(size, size) / 2,
                               Glyphs::pixmap("plus", size, ModernStyle::white(0.8), devicePixelRatioF()));
        } else {
            constexpr int playerHeight = 94;
            if (m_player.isNull() || m_player.devicePixelRatio() != devicePixelRatioF()) {
                m_player = SkinRender::player(m_texture, m_slimArms, playerHeight, devicePixelRatioF());
            }
            painter.setPen(Qt::NoPen);
            painter.setBrush(ModernStyle::white(m_shown || hovered ? 0.12 : 0.07));
            painter.drawRoundedRect(tile, s_tileRadius, s_tileRadius);
            QPainterPath clip;
            clip.addRoundedRect(tile, s_tileRadius, s_tileRadius);
            painter.save();
            painter.setClipPath(clip);
            painter.drawPixmap(QPointF(tile.center().x() - m_player.deviceIndependentSize().width() / 2, 6), m_player);
            painter.restore();
            if (m_shown) {
                painter.setBrush(Qt::NoBrush);
                painter.setPen(QPen(m_used ? ModernStyle::accentLine() : ModernStyle::Pending, 2));
                painter.drawRoundedRect(tile.adjusted(1, 1, -1, -1), s_tileRadius - 1, s_tileRadius - 1);
            }
            if (m_used) {
                constexpr int size = 11;
                const QRectF badge(tile.right() - 21, tile.bottom() - 21, 16, 16);
                painter.setPen(Qt::NoPen);
                painter.setBrush(ModernStyle::accent());
                painter.drawEllipse(badge);
                painter.drawPixmap(badge.center() - QPointF(size, size) / 2,
                                   Glyphs::pixmap("check", size, ModernStyle::onAccent(), devicePixelRatioF()));
            }
        }
        if (hasFocus() && window()->testAttribute(Qt::WA_KeyboardFocusChange)) {
            painter.setBrush(Qt::NoBrush);
            painter.setPen(QPen(ModernStyle::white(0.8), 2));
            painter.drawRoundedRect(tile.adjusted(1, 1, -1, -1), s_tileRadius - 1, s_tileRadius - 1);
        }
    }

   private:
    QString m_skin;
    QImage m_texture;
    QPixmap m_player;
    bool m_slimArms;
    bool m_shown = false;
    bool m_used = false;
};

SkinPanel::SkinPanel(QWidget* parent) : Panel(parent)
{
    setFixedWidth(ModernStyle::SkinPanelWidth);
    setAcceptDrops(true);
    WindowFrame::setDragArea(this);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 12);
    layout->setSpacing(0);

    // title
    m_title = new QLabel(this);
    m_title->setAttribute(Qt::WA_TransparentForMouseEvents);
    QFont titleFont = QApplication::font();
    titleFont.setPointSizeF(10.5);  // 14 pixels
    titleFont.setWeight(QFont::DemiBold);
    m_title->setFont(titleFont);

    m_addMenu = new QMenu(this);
    m_addFile = m_addMenu->addAction(QString(), this, [this] {
        const auto filter = QMimeDatabase().mimeTypeForName("image/png").filterString();
        addFiles(QFileDialog::getOpenFileNames(this, tr("Add skins"), QString(), filter));
    });
    m_addUrl = m_addMenu->addAction(QString(), this, [this] {
        const QString address = QInputDialog::getText(this, tr("Add skin"), tr("Web address of the image:")).trimmed();
        if (!address.isEmpty()) {
            addWith([this, address] { return SkinActions::addFromUrl(window(), *m_skins, address); });
        }
    });
    m_addPlayer = m_addMenu->addAction(QString(), this, [this] {
        const QString player = QInputDialog::getText(this, tr("Add skin"), tr("Name of the player:")).trimmed();
        if (!player.isEmpty()) {
            addWith([this, player] { return SkinActions::addFromPlayer(window(), *m_skins, m_account, player); });
        }
    });
    m_addButton = new ModernButton("plus", this);
    m_addButton->setTileSize({ 36, 36 });
    m_addButton->setRadius(11);
    m_addButton->setMenu(m_addMenu);
    m_addButton->setPopupMode(QToolButton::InstantPopup);

    auto* header = new QHBoxLayout();
    header->setContentsMargins(18, 0, 10, 0);
    header->addWidget(m_title);
    header->addStretch();
    header->addWidget(m_addButton);
    header->addStrut(ModernStyle::HeaderHeight);
    layout->addLayout(header);

    m_stage = new SkinStage(this);
    layout->addWidget(m_stage);

    // actions
    constexpr int inner = ModernStyle::SkinPanelWidth - 2 * s_margin;
    constexpr int spacing = 8;
    m_undoButton = new ModernButton("undo", this);
    m_undoButton->setTileSize({ s_buttonSize, s_buttonSize });
    connect(m_undoButton, &QAbstractButton::clicked, this, [this] { setLook(usedLook()); });

    m_applyButton = new ModernButton(QString(), this);
    m_applyButton->setTileSize({ inner - 2 * (s_buttonSize + spacing), s_buttonSize });
    m_applyButton->setAccent(ModernButton::Accent::Fill);
    connect(m_applyButton, &QAbstractButton::clicked, this, &SkinPanel::apply);

    m_usedLabel = new ModernButton(QString(), this);
    m_usedLabel->setTileSize({ inner - s_buttonSize - spacing, s_buttonSize });
    m_usedLabel->setGlyphSize(15);
    m_usedLabel->setAccent(ModernButton::Accent::Glyph);
    m_usedLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_usedLabel->setFocusPolicy(Qt::NoFocus);

    m_optionsButton = new ModernButton("more", this);
    m_optionsButton->setTileSize({ s_buttonSize, s_buttonSize });
    m_optionsButton->setMenu(new QMenu(this));
    m_optionsButton->setPopupMode(QToolButton::InstantPopup);
    connect(m_optionsButton->menu(), &QMenu::aboutToShow, this, &SkinPanel::populateOptions);

    auto* actions = new QHBoxLayout();
    actions->setContentsMargins(s_margin, 8, s_margin, 4);
    actions->setSpacing(spacing);
    for (auto* button : { m_undoButton, m_applyButton, m_usedLabel, m_optionsButton }) {
        actions->addWidget(button);
    }
    layout->addLayout(actions);

    // all of the skins
    auto* tiles = new QWidget();
    m_grid = new QGridLayout(tiles);
    m_grid->setContentsMargins(s_margin, 8, s_margin, 12);
    m_grid->setSpacing(s_tileSpacing);
    m_grid->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    auto* scroll = new QScrollArea(this);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setFocusPolicy(Qt::NoFocus);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setWidget(tiles);
    // the panel behind shows through
    tiles->setAutoFillBackground(false);
    scroll->viewport()->setAutoFillBackground(false);
    layout->addWidget(scroll, 1);

    m_accountButton = new AccountButton(this);
    auto* accountRow = new QHBoxLayout();
    accountRow->setContentsMargins(12, 8, 12, 0);
    accountRow->addWidget(m_accountButton);
    layout->addLayout(accountRow);

    retranslate();
}

SkinPanel::~SkinPanel()
{
    // the list still emits signals while it is being destroyed
    suspend();
}

void SkinPanel::changeEvent(QEvent* event)
{
    Panel::changeEvent(event);
    if (event->type() == QEvent::LanguageChange) {
        retranslate();
        refresh();
    }
}

void SkinPanel::retranslate()
{
    m_title->setText(tr("Skins"));
    m_addFile->setText(tr("PNG file..."));
    m_addUrl->setText(tr("Web address..."));
    m_addPlayer->setText(tr("Player name..."));
    m_addButton->setToolTip(tr("Add skin"));
    m_addButton->setAccessibleName(tr("Add skin"));
    m_undoButton->setToolTip(tr("Go back to the skin in use"));
    m_undoButton->setAccessibleName(tr("Go back to the skin in use"));
    m_applyButton->setLabel(tr("Change skin"), ModernStyle::onAccent());
    m_applyButton->setAccessibleName(tr("Change skin"));
    m_optionsButton->setToolTip(tr("Skin options"));
    m_optionsButton->setAccessibleName(tr("Skin options"));
}

void SkinPanel::suspend()
{
    m_suspended = true;
    if (m_skins != nullptr) {
        m_skins->disconnect(this);
        m_skins.reset();
    }
}

void SkinPanel::resume()
{
    m_suspended = false;
    setAccount(APPLICATION->accounts()->defaultAccount());
}

void SkinPanel::setAccount(const MinecraftAccountPtr& account)
{
    if (m_suspended) {
        return;
    }
    // the skins are shown even if they can not be used
    const bool changed = account ? account != m_account : (!m_account || m_account->accountType() != AccountType::Offline);
    if (changed) {
        if (m_skins != nullptr) {
            m_skins->disconnect(this);
            m_skins.reset();
        }
        m_account = account ? account : MinecraftAccount::createOffline(QString());
    }

    const auto& skin = m_account->accountData()->minecraftProfile.skin;
    if (m_skins != nullptr && usedLook().skin.isEmpty() && !skin.url.isEmpty() && !skin.data.isEmpty()) {
        // it was changed outside of the launcher
        m_skins->update();
    }
    if (m_skins == nullptr) {
        m_skins = std::make_unique<SkinList>(nullptr, APPLICATION->settings()->get("SkinsDir").toString(), m_account);
        connect(m_skins.get(), &QAbstractItemModel::modelReset, this, &SkinPanel::rebuild);
        connect(m_skins.get(), &QAbstractItemModel::rowsInserted, this, &SkinPanel::rebuild);
        connect(m_skins.get(), &QAbstractItemModel::dataChanged, this, &SkinPanel::rebuild);
        if (changed) {
            m_pending = false;
        }
        rebuild();
        return;
    }
    if (!m_pending) {
        m_look = usedLook();
    }
    refresh();
}

SkinPanel::Look SkinPanel::usedLook() const
{
    const auto& profile = m_account->accountData()->minecraftProfile;
    if (profile.skin.url.isEmpty()) {
        return {};
    }
    const int index = m_skins->getSelectedAccountSkin();
    if (index < 0) {
        return {};
    }
    const bool slim = profile.skin.variant.compare("slim", Qt::CaseInsensitive) == 0;
    return { m_skins->index(index).data(Qt::UserRole).toString(), slim ? SkinModel::SLIM : SkinModel::CLASSIC, profile.currentCape };
}

SkinPanel::Look SkinPanel::lookOf(const QString& key) const
{
    const Look used = usedLook();
    const auto* skin = m_skins->skin(key);
    if (skin == nullptr || key == used.skin) {
        return used;
    }
    // changing only the skin should not take the cape off
    const auto& profile = m_account->accountData()->minecraftProfile;
    return { key, skin->getModel(), profile.capes.contains(skin->getCapeId()) ? skin->getCapeId() : profile.currentCape };
}

bool SkinPanel::canApply() const
{
    return m_account->accountType() == AccountType::MSA && !m_account->isActive();
}

void SkinPanel::rebuild()
{
    for (auto* tile : std::as_const(m_tiles)) {
        tile->hide();
        tile->deleteLater();
    }
    m_tiles.clear();

    const auto add = [this](SkinTile* tile) {
        const auto index = static_cast<int>(m_tiles.size());
        m_grid->addWidget(tile, index / s_columns, index % s_columns);
        m_tiles.append(tile);
    };
    auto* parent = m_grid->parentWidget();
    for (int i = 0; i < m_skins->rowCount(); ++i) {
        const QString key = m_skins->index(i).data(Qt::UserRole).toString();
        const auto* skin = m_skins->skin(key);
        auto* tile = new SkinTile(key, skin->getTexture(), skin->getModel() == SkinModel::SLIM, parent);
        tile->setToolTip(key);
        tile->setAccessibleName(key);
        connect(tile, &QAbstractButton::clicked, this, [this, key] { setLook(lookOf(key)); });
        add(tile);
    }
    auto* addTile = new SkinTile(QString(), QImage(), false, parent);
    addTile->setToolTip(tr("Add skin"));
    addTile->setAccessibleName(tr("Add skin"));
    connect(addTile, &QAbstractButton::clicked, this,
            [this, addTile] { m_addMenu->popup(addTile->mapToGlobal(QPoint(0, s_tileSize + 4))); });
    add(addTile);

    if (!m_pending || m_skins->skin(m_look.skin) == nullptr) {
        m_look = usedLook();
    }
    refresh();
}

void SkinPanel::refresh()
{
    if (m_skins == nullptr) {
        return;
    }
    const Look used = usedLook();
    const auto* skin = m_skins->skin(m_look.skin);
    m_pending = skin != nullptr && m_look != used;

    m_stage->setSkin(skin != nullptr ? skin->getTexture() : QImage(), m_look.model == SkinModel::SLIM);
    m_stage->setNotice(m_pending ? tr("Not applied") : QString());

    m_undoButton->setVisible(m_pending);
    m_undoButton->setEnabled(!used.skin.isEmpty());
    m_applyButton->setVisible(m_pending);
    m_applyButton->setEnabled(canApply());
    m_applyButton->setToolTip(m_account->accountType() == AccountType::MSA ? QString()
                                                                           : tr("Only Microsoft accounts can change their skin"));
    m_usedLabel->setVisible(!m_pending);
    m_usedLabel->setGlyph(skin != nullptr ? "check" : QString());
    m_usedLabel->setLabel(skin != nullptr ? tr("In use") : tr("Choose a skin"), ModernStyle::white(0.7));
    m_optionsButton->setEnabled(skin != nullptr);

    for (auto* tile : std::as_const(m_tiles)) {
        const bool shown = !tile->skin().isEmpty() && tile->skin() == m_look.skin;
        const auto* tileSkin = m_skins->skin(tile->skin());
        const bool slim = shown ? m_look.model == SkinModel::SLIM : tileSkin != nullptr && tileSkin->getModel() == SkinModel::SLIM;
        tile->setState(shown, !tile->skin().isEmpty() && tile->skin() == used.skin, slim);
    }
}

void SkinPanel::setLook(const Look& look)
{
    m_look = look;
    refresh();
}

void SkinPanel::apply()
{
    const auto* skin = m_skins->skin(m_look.skin);
    if (skin == nullptr || !canApply()) {
        return;
    }
    // the list may be reloaded while it is being sent
    const Look look = m_look;
    const QString path = skin->getPath();
    m_suspended = true;
    const bool applied = SkinActions::upload(window(), m_account, path, look.model == SkinModel::SLIM ? "SLIM" : "CLASSIC", look.cape);

    if (applied) {
        const QString url = m_account->accountData()->minecraftProfile.skin.url;
        for (int i = 0; i < m_skins->rowCount(); ++i) {
            const QString key = m_skins->index(i).data(Qt::UserRole).toString();
            auto* other = m_skins->skin(key);
            if (key == look.skin) {
                other->setURL(url);
                other->setModel(look.model);
                other->setCapeId(look.cape);
            } else if (other->getURL() == url) {
                // copies of a skin have the same address, which says which one is in use
                other->setURL(QString());
            }
        }
        m_skins->save();
        m_look = usedLook();
    }
    // the account may have changed meanwhile
    resume();
}

void SkinPanel::populateOptions()
{
    auto* menu = m_optionsButton->menu();
    menu->clear();
    qDeleteAll(menu->findChildren<QMenu*>(Qt::FindDirectChildrenOnly));

    // the skin in use only changes in the account, while the other ones also remember their options
    const auto change = [this](const Look& look) {
        if (look.skin != usedLook().skin) {
            if (auto* skin = m_skins->skin(look.skin); skin != nullptr) {
                skin->setModel(look.model);
                skin->setCapeId(look.cape);
                m_skins->save();
            }
        }
        setLook(look);
    };

    // the style of the menus does not show which actions with an icon are checked, so it goes where the shortcuts are
    const auto marked = [](const QString& name, bool current) { return current ? name + QStringLiteral("\t\u2713") : name; };

    loadCapes();
    const auto& capes = m_account->accountData()->minecraftProfile.capes;
    auto* capeMenu = menu->addMenu(tr("Change cape"));
    capeMenu->setEnabled(!capes.isEmpty());
    const auto addCape = [&](const QString& name, const QString& id) {
        auto* action = capeMenu->addAction(marked(name, m_look.cape == id), this, [this, change, id] {
            Look look = m_look;
            look.cape = id;
            change(look);
        });
        return action;
    };
    addCape(tr("No cape"), QString());
    for (const auto& cape : capes) {
        QImage image;
        if (image.load(FS::PathCombine(m_skins->getDir(), "capes", cape.id + ".png"))) {
            addCape(cape.alias, cape.id)
                ->setIcon(QPixmap::fromImage(image.copy(1, 1, 10, 16).scaled(40, 64, Qt::IgnoreAspectRatio, Qt::FastTransformation)));
        } else {
            addCape(cape.alias, cape.id);
        }
    }

    auto* armsMenu = menu->addMenu(tr("Arm type"));
    const auto addArms = [&](const QString& name, SkinModel::Model model) {
        armsMenu->addAction(marked(name, m_look.model == model), this, [this, change, model] {
            Look look = m_look;
            look.model = model;
            change(look);
        });
    };
    addArms(tr("Classic"), SkinModel::CLASSIC);
    addArms(tr("Slim"), SkinModel::SLIM);

    menu->addAction(tr("Rename..."), this, &SkinPanel::renameSkin);
    menu->addAction(tr("Delete from the launcher"), this, &SkinPanel::deleteSkin)->setEnabled(m_look.skin != usedLook().skin);
}

void SkinPanel::loadCapes()
{
    const QString folder = FS::PathCombine(m_skins->getDir(), "capes");
    NetJob::Ptr job;
    for (const auto& cape : m_account->accountData()->minecraftProfile.capes) {
        const QString path = FS::PathCombine(folder, cape.id + ".png");
        if (QFileInfo::exists(path) || cape.url.isEmpty()) {
            continue;
        }
        if (!job) {
            job.reset(new NetJob(tr("Download capes"), APPLICATION->network()));
            job->setAskRetry(false);
        }
        job->addNetAction(Net::Request::makeFile(cape.url, path));
    }
    if (job) {
        // their pictures will be there the next time that the menu is open
        connect(job.get(), &Task::finished, this, [job]() mutable { job.reset(); });
        job->start();
    }
}

void SkinPanel::renameSkin()
{
    const QString key = m_look.skin;
    bool accepted = false;
    QString name = QInputDialog::getText(this, tr("Rename skin"), tr("New name:"), QLineEdit::Normal, key, &accepted);
    name = FS::RemoveInvalidFilenameChars(name.trimmed());
    const int index = m_skins->getSkinIndex(key);
    if (!accepted || name.isEmpty() || name == key || index < 0) {
        return;
    }
    if (!m_skins->setData(m_skins->index(index), name, Qt::EditRole)) {
        CustomMessageBox::selectable(this, tr("Rename skin"), tr("There is already a skin with this name."), QMessageBox::Warning)->exec();
        return;
    }
    if (m_look.skin == key) {
        m_look.skin = name;
    }
    rebuild();
}

void SkinPanel::deleteSkin()
{
    const QString key = m_look.skin;
    const auto response = CustomMessageBox::selectable(this, tr("Delete skin"), tr("Delete \"%1\" from the launcher?").arg(key),
                                                       QMessageBox::Warning, QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
                              ->exec();
    if (response != QMessageBox::Yes) {
        return;
    }
    if (!m_skins->deleteSkin(key, true)) {
        m_skins->deleteSkin(key, false);
    }
    rebuild();
}

void SkinPanel::addWith(const std::function<QString()>& add)
{
    const QString name = add();
    if (name.isEmpty()) {
        return;
    }
    m_skins->update();
    setLook(lookOf(name));
}

void SkinPanel::addFiles(const QStringList& paths)
{
    QStringList before;
    for (int i = 0; i < m_skins->rowCount(); ++i) {
        before << m_skins->index(i).data(Qt::UserRole).toString();
    }
    QStringList problems;
    for (const auto& path : paths) {
        if (const QString problem = m_skins->installSkin(path); !problem.isEmpty()) {
            problems << QStringLiteral("%1: %2").arg(QFileInfo(path).fileName(), problem);
        }
    }
    m_skins->update();

    QString added;
    for (int i = 0; i < m_skins->rowCount(); ++i) {
        const QString key = m_skins->index(i).data(Qt::UserRole).toString();
        if (!before.contains(key)) {
            added = key;
        }
    }
    if (!added.isEmpty()) {
        setLook(lookOf(added));
    }
    if (!problems.isEmpty()) {
        CustomMessageBox::selectable(this, tr("Could not add the skin"), problems.join('\n'), QMessageBox::Critical)->exec();
    }
}

void SkinPanel::dragEnterEvent(QDragEnterEvent* event)
{
    for (const auto& url : event->mimeData()->urls()) {
        if (url.isLocalFile() && url.path().endsWith(".png", Qt::CaseInsensitive)) {
            event->setDropAction(Qt::CopyAction);
            event->accept();
            return;
        }
    }
}

void SkinPanel::dropEvent(QDropEvent* event)
{
    QStringList paths;
    for (const auto& url : event->mimeData()->urls()) {
        if (url.isLocalFile()) {
            paths << url.toLocalFile();
        }
    }
    event->setDropAction(Qt::CopyAction);
    event->accept();
    // the other program waits until this returns
    QMetaObject::invokeMethod(this, [this, paths] { addFiles(paths); }, Qt::QueuedConnection);
}
