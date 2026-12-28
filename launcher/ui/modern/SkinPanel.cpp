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
#include <QScrollBar>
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

    /// @param behind whether the player shows the cape, instead of the face
    void setSkin(const QImage& texture, bool slimArms, const QImage& cape, bool behind)
    {
        if (texture.cacheKey() != m_texture.cacheKey() || slimArms != m_slimArms || cape.cacheKey() != m_cape.cacheKey() ||
            behind != m_behind) {
            m_texture = texture;
            m_slimArms = slimArms;
            m_cape = cape;
            m_behind = behind;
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
            m_player = m_behind ? SkinRender::playerFromBehind(m_texture, m_cape, m_slimArms, playerHeight, devicePixelRatioF())
                                : SkinRender::player(m_texture, m_slimArms, playerHeight, devicePixelRatioF());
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
    QImage m_cape;
    QPixmap m_player;
    QString m_notice;
    bool m_slimArms = false;
    bool m_behind = false;
};

/// A name at the top of the panel, which chooses what is listed
class HeaderTab : public QAbstractButton {
   public:
    explicit HeaderTab(QWidget* parent) : QAbstractButton(parent)
    {
        setAttribute(Qt::WA_Hover);
        setFocusPolicy(Qt::TabFocus);
        setCheckable(true);
        setAutoExclusive(true);
        QFont tabFont = QApplication::font();
        tabFont.setPointSizeF(10.5);  // 14 pixels
        tabFont.setWeight(QFont::DemiBold);
        setFont(tabFont);
    }

    QSize sizeHint() const override { return { fontMetrics().horizontalAdvance(text()) + 20, 30 }; }

   protected:
    void paintEvent([[maybe_unused]] QPaintEvent* event) override
    {
        constexpr qreal radius = 10;
        const bool hovered = underMouse() || isDown();
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        if (isChecked() || hovered) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(ModernStyle::white(isChecked() ? ModernStyle::ToneHover : ModernStyle::ToneRest));
            painter.drawRoundedRect(QRectF(rect()), radius, radius);
        }
        painter.setPen(ModernStyle::white(isChecked() ? 1 : (hovered ? 0.8 : 0.55)));
        painter.drawText(rect(), Qt::AlignCenter, text());
        if (hasFocus() && window()->testAttribute(Qt::WA_KeyboardFocusChange)) {
            painter.setBrush(Qt::NoBrush);
            painter.setPen(QPen(ModernStyle::white(0.8), 2));
            painter.drawRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), radius - 1, radius - 1);
        }
    }
};

/// Something that can be chosen
class LookTile : public QToolButton {
   public:
    LookTile(const QString& key, const QString& name, QWidget* parent) : QToolButton(parent), m_key(key)
    {
        setAttribute(Qt::WA_Hover);
        setFocusPolicy(Qt::TabFocus);
        setFixedSize(s_tileSize, s_tileSize);
        setToolTip(name);
        setAccessibleName(name);
    }

    QString key() const { return m_key; }

    void setState(bool shown, bool used)
    {
        m_shown = shown;
        m_used = used;
        update();
    }

   protected:
    /// The corners are already clipped
    virtual void paintPicture(QPainter& painter, const QRectF& tile) = 0;

    virtual void paintTile(QPainter& painter, const QRectF& tile, bool hovered)
    {
        painter.setPen(Qt::NoPen);
        painter.setBrush(ModernStyle::white(m_shown || hovered ? 0.12 : 0.07));
        painter.drawRoundedRect(tile, s_tileRadius, s_tileRadius);
        QPainterPath clip;
        clip.addRoundedRect(tile, s_tileRadius, s_tileRadius);
        painter.save();
        painter.setClipPath(clip);
        paintPicture(painter, tile);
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

    void paintGlyph(QPainter& painter, const QRectF& tile, const QString& glyph, int size, qreal strength)
    {
        painter.save();
        painter.setOpacity(painter.opacity() * strength);
        painter.drawPixmap(tile.center() - QPointF(size, size) / 2, Glyphs::pixmap(glyph, size, Qt::white, devicePixelRatioF()));
        painter.restore();
    }

    void paintEvent([[maybe_unused]] QPaintEvent* event) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const QRectF tile(rect());
        if (!isEnabled()) {
            painter.setOpacity(0.35);
        }
        paintTile(painter, tile, isEnabled() && (underMouse() || isDown()));
        if (hasFocus() && window()->testAttribute(Qt::WA_KeyboardFocusChange)) {
            painter.setBrush(Qt::NoBrush);
            painter.setPen(QPen(ModernStyle::white(0.8), 2));
            painter.drawRoundedRect(tile.adjusted(1, 1, -1, -1), s_tileRadius - 1, s_tileRadius - 1);
        }
    }

   private:
    QString m_key;
    bool m_shown = false;
    bool m_used = false;
};

/// A skin from the waist up
class SkinTile : public LookTile {
   public:
    SkinTile(const QString& skin, const QImage& texture, bool slimArms, QWidget* parent)
        : LookTile(skin, skin, parent), m_texture(texture), m_slimArms(slimArms)
    {}

    void setSlimArms(bool slimArms)
    {
        if (m_slimArms != slimArms) {
            m_slimArms = slimArms;
            m_player = {};
            update();
        }
    }

   protected:
    void paintPicture(QPainter& painter, const QRectF& tile) override
    {
        constexpr int playerHeight = 94;
        if (m_player.isNull() || m_player.devicePixelRatio() != devicePixelRatioF()) {
            m_player = SkinRender::player(m_texture, m_slimArms, playerHeight, devicePixelRatioF());
        }
        painter.drawPixmap(QPointF(tile.center().x() - m_player.deviceIndependentSize().width() / 2, 6), m_player);
    }

   private:
    QImage m_texture;
    QPixmap m_player;
    bool m_slimArms;
};

/// The place to add another skin
class AddTile : public LookTile {
   public:
    using LookTile::LookTile;

   protected:
    void paintTile(QPainter& painter, const QRectF& tile, bool hovered) override
    {
        QPen dashes(ModernStyle::white(hovered ? 0.45 : 0.26), 1.5, Qt::CustomDashLine, Qt::FlatCap);
        dashes.setDashPattern({ 3, 2.5 });
        painter.setPen(dashes);
        painter.setBrush(ModernStyle::white(hovered ? ModernStyle::ToneRest : 0));
        painter.drawRoundedRect(tile.adjusted(0.75, 0.75, -0.75, -0.75), s_tileRadius, s_tileRadius);
        paintPicture(painter, tile);
    }
    void paintPicture(QPainter& painter, const QRectF& tile) override { paintGlyph(painter, tile, "plus", 19, 1); }
};

/// A cape or, without a key, the choice of not wearing one
class CapeTile : public LookTile {
   public:
    CapeTile(const QString& cape, const QString& name, const QImage& texture, QWidget* parent)
        : LookTile(cape, name, parent), m_back(SkinRender::capeBack(texture))
    {}

   protected:
    void paintPicture(QPainter& painter, const QRectF& tile) override
    {
        if (m_back.isNull()) {
            // the picture of a cape may still be on its way
            paintGlyph(painter, tile, key().isEmpty() ? "ban" : "cape", 20, key().isEmpty() ? 0.85 : 0.35);
            return;
        }
        // texels have the same number of pixels, so that all of them have the same size
        constexpr int height = 48;
        const qreal ratio = devicePixelRatioF();
        const int texel = qMax(1, static_cast<int>(height * ratio / m_back.height()));
        const QSizeF size = QSizeF(m_back.size() * texel) / ratio;
        const QPointF corner = tile.center() - QPointF(size.width(), size.height()) / 2;
        const QPointF aligned(qRound(corner.x() * ratio) / ratio, qRound(corner.y() * ratio) / ratio);
        QPainterPath clip;
        clip.addRoundedRect(QRectF(aligned, size), 2, 2);
        painter.setClipPath(clip, Qt::IntersectClip);
        painter.drawImage(QRectF(aligned, size), m_back);
    }

   private:
    QImage m_back;
};

SkinPanel::SkinPanel(QWidget* parent) : Panel(parent)
{
    setFixedWidth(ModernStyle::SkinPanelWidth);
    setAcceptDrops(true);
    WindowFrame::setDragArea(this);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 12);
    layout->setSpacing(0);

    // what is listed
    m_skinsTab = new HeaderTab(this);
    m_skinsTab->setChecked(true);
    m_capesTab = new HeaderTab(this);
    connect(m_capesTab, &QAbstractButton::toggled, this, &SkinPanel::showCapes);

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
    QSizePolicy addPolicy = m_addButton->sizePolicy();
    addPolicy.setRetainSizeWhenHidden(true);
    m_addButton->setSizePolicy(addPolicy);

    auto* header = new QHBoxLayout();
    header->setContentsMargins(10, 0, 10, 0);
    // as wide as the button at the other side, even while it is hidden, so that the tabs are in the middle
    header->addSpacing(m_addButton->width());
    header->addStretch();
    header->setSpacing(2);
    header->addWidget(m_skinsTab);
    header->addWidget(m_capesTab);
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

    // all of the skins, or of the capes
    auto* lists = new QWidget();
    auto* listsLayout = new QVBoxLayout(lists);
    listsLayout->setContentsMargins(0, 0, 0, 0);
    listsLayout->setSpacing(0);
    const auto addGrid = [lists, listsLayout] {
        auto* grid = new QGridLayout(new QWidget(lists));
        grid->setContentsMargins(s_margin, 8, s_margin, 12);
        grid->setSpacing(s_tileSpacing);
        grid->setAlignment(Qt::AlignTop | Qt::AlignLeft);
        listsLayout->addWidget(grid->parentWidget());
        return grid;
    };
    m_grid = addGrid();
    m_capeGrid = addGrid();
    m_capeGrid->parentWidget()->hide();
    m_noCapes = new QLabel(lists);
    m_noCapes->setWordWrap(true);
    m_noCapes->setContentsMargins(s_margin + 2, 0, s_margin, 12);
    m_noCapes->setStyleSheet("color: rgba(255, 255, 255, 0.55);");
    m_noCapes->hide();
    listsLayout->addWidget(m_noCapes);
    listsLayout->addStretch();

    m_scroll = new QScrollArea(this);
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setFocusPolicy(Qt::NoFocus);
    m_scroll->setWidgetResizable(true);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_scroll->setWidget(lists);
    // the panel behind shows through
    lists->setAutoFillBackground(false);
    m_scroll->viewport()->setAutoFillBackground(false);
    layout->addWidget(m_scroll, 1);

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
    m_skinsTab->setText(tr("Skins"));
    m_capesTab->setText(tr("Capes"));
    for (auto* tab : { m_skinsTab, m_capesTab }) {
        tab->setFixedSize(tab->sizeHint());
    }
    m_noCapes->setText(tr("This account does not have any capes."));
    m_addFile->setText(tr("PNG file..."));
    m_addUrl->setText(tr("Web address..."));
    m_addPlayer->setText(tr("Player name..."));
    m_addButton->setToolTip(tr("Add skin"));
    m_addButton->setAccessibleName(tr("Add skin"));
    m_undoButton->setToolTip(tr("Go back to the skin in use"));
    m_undoButton->setAccessibleName(tr("Go back to the skin in use"));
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
    if (m_showsCapes) {
        loadCapes();
    }
    rebuildCapes();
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
    if (m_addTile != nullptr) {
        m_addTile->hide();
        m_addTile->deleteLater();
    }

    int count = 0;
    const auto add = [this, &count](QWidget* tile) {
        m_grid->addWidget(tile, count / s_columns, count % s_columns);
        ++count;
    };
    auto* parent = m_grid->parentWidget();
    for (int i = 0; i < m_skins->rowCount(); ++i) {
        const QString key = m_skins->index(i).data(Qt::UserRole).toString();
        const auto* skin = m_skins->skin(key);
        auto* tile = new SkinTile(key, skin->getTexture(), skin->getModel() == SkinModel::SLIM, parent);
        connect(tile, &QAbstractButton::clicked, this, [this, key] { setLook(lookOf(key)); });
        add(tile);
        m_tiles.append(tile);
    }
    m_addTile = new AddTile(QString(), tr("Add skin"), parent);
    connect(m_addTile, &QAbstractButton::clicked, this, [this] { m_addMenu->popup(m_addTile->mapToGlobal(QPoint(0, s_tileSize + 4))); });
    add(m_addTile);

    if (!m_pending || m_skins->skin(m_look.skin) == nullptr) {
        m_look = usedLook();
    }
    if (m_showsCapes) {
        loadCapes();
    }
    rebuildCapes();
}

void SkinPanel::rebuildCapes()
{
    for (auto* tile : std::as_const(m_capeTiles)) {
        tile->hide();
        tile->deleteLater();
    }
    m_capeTiles.clear();
    m_capes.clear();

    const auto& capes = m_account->accountData()->minecraftProfile.capes;
    const auto add = [this](const QString& id, const QString& name) {
        auto* tile = new CapeTile(id, name, m_capes.value(id), m_capeGrid->parentWidget());
        connect(tile, &QAbstractButton::clicked, this, [this, id] {
            Look look = m_look;
            look.cape = id;
            changeLook(look);
        });
        const auto index = static_cast<int>(m_capeTiles.size());
        m_capeGrid->addWidget(tile, index / s_columns, index % s_columns);
        m_capeTiles.append(tile);
    };
    add(QString(), tr("No cape"));
    for (const auto& cape : capes) {
        if (QImage image; image.load(FS::PathCombine(m_skins->getDir(), "capes", cape.id + ".png"))) {
            m_capes.insert(cape.id, image);
        }
        add(cape.id, cape.alias);
    }
    m_noCapes->setVisible(m_showsCapes && capes.isEmpty());
    refresh();
}

void SkinPanel::showCapes(bool show)
{
    m_showsCapes = show;
    m_grid->parentWidget()->setVisible(!show);
    m_capeGrid->parentWidget()->setVisible(show);
    m_noCapes->setVisible(show && m_account && m_account->accountData()->minecraftProfile.capes.isEmpty());
    // capes come with the account
    m_addButton->setVisible(!show);
    m_scroll->verticalScrollBar()->setValue(0);
    if (show && m_skins != nullptr) {
        loadCapes();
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

    m_stage->setSkin(skin != nullptr ? skin->getTexture() : QImage(), m_look.model == SkinModel::SLIM, m_capes.value(m_look.cape),
                     m_showsCapes);
    m_stage->setNotice(m_pending ? tr("Not applied") : QString());

    m_undoButton->setVisible(m_pending);
    m_undoButton->setEnabled(!used.skin.isEmpty());
    m_applyButton->setVisible(m_pending);
    m_applyButton->setEnabled(canApply());
    const bool onlyCape = m_look.skin == used.skin && m_look.model == used.model;
    const QString applyText = onlyCape ? tr("Change cape") : tr("Change skin");
    m_applyButton->setLabel(applyText, ModernStyle::onAccent());
    m_applyButton->setAccessibleName(applyText);
    m_applyButton->setToolTip(m_account->accountType() == AccountType::MSA ? QString()
                                                                           : tr("Only Microsoft accounts can change their skin"));
    m_usedLabel->setVisible(!m_pending);
    m_usedLabel->setGlyph(skin != nullptr ? "check" : QString());
    m_usedLabel->setLabel(skin != nullptr ? tr("In use") : tr("Choose a skin"), ModernStyle::white(0.7));
    m_optionsButton->setEnabled(skin != nullptr);

    for (auto* tile : std::as_const(m_tiles)) {
        const bool shown = tile->key() == m_look.skin;
        const auto* tileSkin = m_skins->skin(tile->key());
        tile->setSlimArms(shown ? m_look.model == SkinModel::SLIM : tileSkin != nullptr && tileSkin->getModel() == SkinModel::SLIM);
        tile->setState(shown, tile->key() == used.skin);
    }
    const QString usedCape = m_account->accountData()->minecraftProfile.currentCape;
    for (auto* tile : std::as_const(m_capeTiles)) {
        // a cape is sent together with the skin
        tile->setEnabled(skin != nullptr);
        tile->setState(tile->key() == (skin != nullptr ? m_look.cape : usedCape), tile->key() == usedCape);
    }
}

void SkinPanel::setLook(const Look& look)
{
    m_look = look;
    refresh();
}

void SkinPanel::changeLook(const Look& look)
{
    // the skin in use only changes in the account, while the other ones also remember their options
    if (look.skin != usedLook().skin) {
        if (auto* skin = m_skins->skin(look.skin); skin != nullptr) {
            skin->setModel(look.model);
            skin->setCapeId(look.cape);
            m_skins->save();
        }
    }
    setLook(look);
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

    // the style of the menus does not show which actions with an icon are checked, so it goes where the shortcuts are
    const auto marked = [](const QString& name, bool current) { return current ? name + QStringLiteral("\t\u2713") : name; };

    auto* armsMenu = menu->addMenu(tr("Arm type"));
    const auto addArms = [&](const QString& name, SkinModel::Model model) {
        armsMenu->addAction(marked(name, m_look.model == model), this, [this, model] {
            Look look = m_look;
            look.model = model;
            changeLook(look);
        });
    };
    addArms(tr("Classic"), SkinModel::CLASSIC);
    addArms(tr("Slim"), SkinModel::SLIM);

    menu->addAction(tr("Rename..."), this, &SkinPanel::renameSkin);
    menu->addAction(tr("Delete from the launcher"), this, &SkinPanel::deleteSkin)->setEnabled(m_look.skin != usedLook().skin);
}

void SkinPanel::loadCapes()
{
    if (m_loadingCapes) {
        return;
    }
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
        m_loadingCapes = true;
        connect(job.get(), &Task::finished, this, [this, job]() mutable {
            m_loadingCapes = false;
            if (m_skins != nullptr) {
                rebuildCapes();
            }
            job.reset();
        });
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
    m_skinsTab->setChecked(true);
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
        m_skinsTab->setChecked(true);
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
