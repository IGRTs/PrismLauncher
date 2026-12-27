// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#include "GalleryWindow.h"

#include <QApplication>
#include <QCalendarWidget>
#include <QClipboard>
#include <QCloseEvent>
#include <QComboBox>
#include <QDateEdit>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QMimeData>
#include <QPainter>
#include <QScrollBar>
#include <QShortcut>
#include <QStyledItemDelegate>
#include <QTextCharFormat>
#include <QTimer>
#include <QUrl>
#include <algorithm>
#include <utility>

#include "Application.h"
#include "DesktopServices.h"
#include "FileSystem.h"
#include "GalleryModel.h"
#include "InstanceList.h"
#include "icons/IconList.h"
#include "minecraft/MinecraftInstance.h"
#include "settings/SettingsObject.h"
#include "ui/GuiUtil.h"
#include "ui/dialogs/CustomMessageBox.h"
#include "ui/modern/Glyphs.h"
#include "ui/modern/ModernStyle.h"
#include "ui/modern/Panel.h"
#include "ui/modern/WindowFrame.h"

namespace {
constexpr int s_minTileWidth = 220;
constexpr int s_tilePadding = 7;
constexpr int s_captionHeight = 46;
constexpr int s_scrollBarWidth = 12;
constexpr int s_countRole = Qt::UserRole + 1;

enum class Period { Any, Today, Week, Month, Year, Custom };

/// An instance, and how many screenshots it has
class InstanceDelegate : public QStyledItemDelegate {
   public:
    using QStyledItemDelegate::QStyledItemDelegate;

    QSize sizeHint(const QStyleOptionViewItem& /*option*/, const QModelIndex& /*index*/) const override { return { 0, 40 }; }

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        const QRect rect = option.rect.adjusted(0, 1, 0, -1);
        const bool selected = option.state.testFlag(QStyle::State_Selected);
        if (selected || option.state.testFlag(QStyle::State_MouseOver)) {
            painter->setPen(Qt::NoPen);
            painter->setBrush(ModernStyle::white(selected ? 0.15 : ModernStyle::ToneRest));
            painter->drawRoundedRect(rect, 10, 10);
        }

        const int count = index.data(s_countRole).toInt();
        QRect content = rect.adjusted(11, 0, -12, 0);
        const QRect icon(content.left(), content.center().y() - 10, 20, 20);
        index.data(Qt::DecorationRole).value<QIcon>().paint(painter, icon);
        content.setLeft(icon.right() + 11);

        const QString number = QLocale().toString(count);
        painter->setFont(option.font);
        painter->setPen(ModernStyle::white(0.45));
        painter->drawText(content, Qt::AlignVCenter | Qt::AlignRight, number);
        content.setRight(content.right() - option.fontMetrics.horizontalAdvance(number) - 10);
        painter->setPen(ModernStyle::white(count > 0 || selected ? 0.92 : 0.5));
        const QString name = option.fontMetrics.elidedText(index.data().toString(), Qt::ElideRight, content.width());
        painter->drawText(content, Qt::AlignVCenter | Qt::AlignLeft, name);
        painter->restore();
    }
};

/// A screenshot, with its instance and date below
class ShotDelegate : public QStyledItemDelegate {
   public:
    using QStyledItemDelegate::QStyledItemDelegate;

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& /*index*/) const override
    {
        const auto* view = qobject_cast<const QListView*>(option.widget);
        return view != nullptr ? view->gridSize() : QSize(s_minTileWidth, s_minTileWidth);
    }

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        constexpr qreal radius = 10;
        painter->save();
        painter->setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        const QRect tile = option.rect.adjusted(s_tilePadding, s_tilePadding, -s_tilePadding, 0);
        const QRectF picture(tile.left(), tile.top(), tile.width(), tile.width() * 9 / 16);

        painter->setPen(Qt::NoPen);
        painter->setBrush(ModernStyle::white(ModernStyle::ToneRest));
        painter->drawRoundedRect(picture, radius, radius);
        const auto thumbnail = index.data(Qt::DecorationRole).value<QPixmap>();
        if (thumbnail.isNull()) {
            constexpr int size = 26;
            const auto glyph = Glyphs::pixmap("image", size, Qt::white, painter->device()->devicePixelRatioF());
            painter->setOpacity(0.25);
            painter->drawPixmap(QPointF(picture.center().x() - size / 2.0, picture.center().y() - size / 2.0), glyph);
            painter->setOpacity(1);
        } else {
            // a brush, unlike a clip, has smooth edges
            QBrush brush(thumbnail);
            brush.setTransform(QTransform::fromTranslate(picture.left(), picture.top())
                                   .scale(picture.width() / thumbnail.width(), picture.height() / thumbnail.height()));
            painter->setBrush(brush);
            painter->drawRoundedRect(picture, radius, radius);
        }
        if (option.state.testFlag(QStyle::State_MouseOver)) {
            painter->setBrush(ModernStyle::white(ModernStyle::ToneRest));
            painter->drawRoundedRect(picture, radius, radius);
        }
        if (option.state.testFlag(QStyle::State_Selected)) {
            painter->setBrush(Qt::NoBrush);
            painter->setPen(QPen(ModernStyle::accentLine(), 2.5));
            painter->drawRoundedRect(picture.adjusted(-1, -1, 1, 1), radius + 1, radius + 1);
        }

        const int lineHeight = option.fontMetrics.height();
        QRect line(tile.left() + 2, qRound(picture.bottom()) + 6, tile.width() - 4, lineHeight);
        painter->setFont(option.font);
        const auto* instance = APPLICATION->instances()->getInstanceById(index.data(GalleryModel::InstanceIdRole).toString());
        painter->setPen(ModernStyle::white(0.92));
        painter->drawText(line, Qt::AlignLeft | Qt::AlignVCenter,
                          option.fontMetrics.elidedText(instance != nullptr ? instance->name() : QString(), Qt::ElideRight, line.width()));
        line.translate(0, lineHeight + 1);
        painter->setPen(ModernStyle::white(0.5));
        const QString date = QLocale().toString(index.data(GalleryModel::DateRole).toDateTime(), QLocale::ShortFormat);
        painter->drawText(line, Qt::AlignLeft | Qt::AlignVCenter, option.fontMetrics.elidedText(date, Qt::ElideRight, line.width()));
        painter->restore();
    }
};

/// The tiles take the whole width
class ShotGrid : public QListView {
   public:
    using QListView::QListView;

   protected:
    void resizeEvent(QResizeEvent* event) override
    {
        // the scroll bar always has its space, so that the size does not depend on it being shown
        const int available = width() - 2 * frameWidth() - s_scrollBarWidth;
        const int tile = available / qMax(1, available / s_minTileWidth);
        const QSize grid(tile, s_tilePadding + ((tile - 2 * s_tilePadding) * 9 / 16) + s_captionHeight);
        if (grid != gridSize()) {
            setGridSize(grid);
        }
        QListView::resizeEvent(event);
    }
};

/// The style can not round the days
class Calendar : public QCalendarWidget {
   public:
    using QCalendarWidget::QCalendarWidget;

   protected:
    void paintCell(QPainter* painter, const QRect& rect, QDate date) const override
    {
        const bool selected = date == selectedDate();
        const bool otherMonth = date.month() != monthShown() || date.year() != yearShown();
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        if (selected || date == QDate::currentDate()) {
            painter->setPen(Qt::NoPen);
            painter->setBrush(selected ? ModernStyle::accent() : ModernStyle::white(ModernStyle::ToneHover));
            painter->drawRoundedRect(QRectF(rect).adjusted(2, 1, -2, -1), 8, 8);
        }
        painter->setPen(selected ? ModernStyle::onAccent() : ModernStyle::white(otherMonth ? 0.3 : 0.92));
        painter->drawText(rect, Qt::AlignCenter, QLocale().toString(date.day()));
        painter->restore();
    }
};

/// Ends in an ellipsis when it does not fit
class ElidedLabel : public QLabel {
   public:
    using QLabel::QLabel;

   protected:
    void paintEvent(QPaintEvent* /*event*/) override
    {
        QPainter painter(this);
        painter.setPen(palette().color(QPalette::WindowText));
        const QRect area = contentsRect();
        painter.drawText(area, Qt::AlignLeft | Qt::AlignVCenter, fontMetrics().elidedText(text(), Qt::ElideRight, area.width()));
    }
};

template <typename Label = QLabel>
QLabel* createLabel(const char* name, QWidget* parent)
{
    auto* label = new Label(parent);
    label->setObjectName(QLatin1String(name));
    label->setTextFormat(Qt::PlainText);
    // let the frame handle the mouse
    label->setAttribute(Qt::WA_TransparentForMouseEvents);
    return label;
}

void clearBackground(QAbstractItemView* view)
{
    view->setFrameShape(QFrame::NoFrame);
    view->setStyleSheet(QStringLiteral("QListView { background: transparent; border: none; padding: 0; }"));
    view->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    view->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    view->setMouseTracking(true);
}
}  // namespace

GalleryWindow::GalleryWindow(QWidget* parent)
    : QWidget(parent, Qt::Window), m_model(new GalleryModel(this)), m_filter(new GalleryFilter(this)), m_frame(new WindowFrame(this))
{
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowTitle(tr("Screenshot gallery"));
    // with space for the dates
    setMinimumSize(1040, 520);
    m_filter->setSourceModel(m_model);

    // like the main window, it looks the same in every theme
    QPalette colors = palette();
    for (auto role : { QPalette::WindowText, QPalette::Text, QPalette::ButtonText }) {
        colors.setColor(role, ModernStyle::white(0.92));
    }
    setPalette(colors);

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(createSidebar());

    m_contents = new Panel(this);
    m_contents->setColor(ModernStyle::SolidMain);
    WindowFrame::setDragArea(m_contents);
    layout->addWidget(m_contents, 1);
    auto* contentsLayout = new QVBoxLayout(m_contents);
    contentsLayout->setContentsMargins(0, 0, 0, 0);
    contentsLayout->setSpacing(4);
    contentsLayout->addWidget(createHeader());
    createGrid();
    auto* gridLayout = new QHBoxLayout();
    gridLayout->setContentsMargins(15, 0, 3, 10);
    gridLayout->addWidget(m_grid);
    gridLayout->addWidget(m_empty);
    contentsLayout->addLayout(gridLayout, 1);

    const auto update = [this] {
        updateInstances();
        updateLabels();
    };
    connect(m_model, &GalleryModel::refreshed, this, update);
    update();
    connect(
        m_model, &GalleryModel::refreshed, m_grid, [this] { QTimer::singleShot(0, m_grid, &QListView::scrollToTop); },
        Qt::SingleShotConnection);
    m_model->refresh();

    m_frame->attach();
    resize(1120, 720);
    restoreGeometry(QByteArray::fromBase64(APPLICATION->settings()->get("GalleryWindowGeometry").toString().toUtf8()));
}

QWidget* GalleryWindow::createSidebar()
{
    m_sidebar = new Panel(this);
    m_sidebar->setFixedWidth(ModernStyle::PageListWidth);
    m_sidebar->setColor(m_frame->isCustom() ? ModernStyle::black(ModernStyle::ShadeSide) : ModernStyle::SolidSide);
    WindowFrame::setDragArea(m_sidebar);
    auto* layout = new QVBoxLayout(m_sidebar);
    layout->setContentsMargins(12, 0, 12, 12);
    layout->setSpacing(4);

    auto* title = createLabel("windowTitle", m_sidebar);
    title->setText(windowTitle());
    title->setMinimumHeight(ModernStyle::HeaderHeight);
    title->setContentsMargins(10, 8, 10, 8);
    layout->addWidget(title);

    m_instances = new QListWidget(m_sidebar);
    clearBackground(m_instances);
    m_instances->setItemDelegate(new InstanceDelegate(m_instances));
    m_instances->setAccessibleName(tr("Instances"));
    connect(m_instances, &QListWidget::currentItemChanged, this, [this](const QListWidgetItem* item) {
        if (item != nullptr) {
            m_filter->setInstance(item->data(Qt::UserRole).toString());
            m_grid->scrollToTop();
            updateLabels();
        }
    });
    layout->addWidget(m_instances, 1);
    return m_sidebar;
}

QWidget* GalleryWindow::createHeader()
{
    auto* header = new QWidget(m_contents);
    header->setFixedHeight(ModernStyle::HeaderHeight + 6);
    WindowFrame::setDragArea(header);
    auto* layout = new QHBoxLayout(header);
    layout->setContentsMargins(22, 0, 12, 0);
    layout->setSpacing(10);

    m_title = createLabel<ElidedLabel>("pageTitle", header);
    // a long name must not make the window wider
    m_title->setMinimumWidth(60);
    m_title->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    layout->addWidget(m_title, 1);
    m_count = createLabel("galleryCount", header);
    QPalette dimmed = palette();
    dimmed.setColor(QPalette::WindowText, ModernStyle::white(0.5));
    m_count->setPalette(dimmed);
    layout->addWidget(m_count);

    m_customPeriod = new QWidget(header);
    auto* customLayout = new QHBoxLayout(m_customPeriod);
    customLayout->setContentsMargins(0, 0, 0, 0);
    customLayout->setSpacing(6);
    const auto addDate = [this, customLayout](const QString& name) {
        auto* edit = new QDateEdit(QDate::currentDate(), m_customPeriod);
        edit->setCalendarPopup(true);
        edit->setAccessibleName(name);
        edit->setToolTip(name);
        auto* calendar = new Calendar(edit);
        edit->setCalendarWidget(calendar);
        calendar->setVerticalHeaderFormat(QCalendarWidget::NoVerticalHeader);
        // the style does not count for the size of the calendar
        calendar->setMinimumSize(286, 244);
        // red by default
        QTextCharFormat weekend;
        weekend.setForeground(ModernStyle::white(0.92));
        calendar->setWeekdayTextFormat(Qt::Saturday, weekend);
        calendar->setWeekdayTextFormat(Qt::Sunday, weekend);
        connect(edit, &QDateEdit::dateChanged, this, &GalleryWindow::updateDates);
        customLayout->addWidget(edit);
        return edit;
    };
    m_from = addDate(tr("From"));
    auto* separator = new QLabel(QStringLiteral("–"), m_customPeriod);
    separator->setPalette(dimmed);
    customLayout->addWidget(separator);
    m_to = addDate(tr("To"));
    m_customPeriod->hide();
    layout->addWidget(m_customPeriod);

    m_period = new QComboBox(header);
    m_period->setAccessibleName(tr("Date"));
    m_period->addItem(tr("Any date"), QVariant::fromValue(Period::Any));
    m_period->addItem(tr("Today"), QVariant::fromValue(Period::Today));
    m_period->addItem(tr("Last 7 days"), QVariant::fromValue(Period::Week));
    m_period->addItem(tr("Last 30 days"), QVariant::fromValue(Period::Month));
    m_period->addItem(tr("This year"), QVariant::fromValue(Period::Year));
    m_period->addItem(tr("Choose dates"), QVariant::fromValue(Period::Custom));
    m_period->setMaxVisibleItems(m_period->count());
    connect(m_period, &QComboBox::currentIndexChanged, this, [this] {
        const bool custom = m_period->currentData().value<Period>() == Period::Custom;
        if (custom && !m_customPeriod->isVisible() && !m_model->shots().isEmpty()) {
            // start with everything
            const QSignalBlocker fromBlocker(m_from);
            const QSignalBlocker toBlocker(m_to);
            m_from->setDate(m_model->shots().last().date.date());
            m_to->setDate(m_model->shots().first().date.date());
        }
        m_customPeriod->setVisible(custom);
        updateDates();
    });
    layout->addWidget(m_period);
    layout->addSpacing(4);
    if (m_frame->captionButtons() != nullptr) {
        layout->addWidget(m_frame->captionButtons());
    }
    return header;
}

void GalleryWindow::createGrid()
{
    m_grid = new ShotGrid(m_contents);
    clearBackground(m_grid);
    m_grid->setViewMode(QListView::IconMode);
    m_grid->setMovement(QListView::Static);
    m_grid->setResizeMode(QListView::Adjust);
    m_grid->setUniformItemSizes(true);
    m_grid->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_grid->setContextMenuPolicy(Qt::CustomContextMenu);
    m_grid->verticalScrollBar()->setSingleStep(40);
    m_grid->setItemDelegate(new ShotDelegate(m_grid));
    m_grid->setModel(m_filter);
    connect(m_grid, &QListView::activated, this, &GalleryWindow::open);
    connect(m_grid, &QListView::customContextMenuRequested, this, &GalleryWindow::showMenu);
    connect(m_grid->selectionModel(), &QItemSelectionModel::selectionChanged, this, &GalleryWindow::updateLabels);

    // the view would copy the names instead of the files
    connect(new QShortcut(QKeySequence::Copy, this), &QShortcut::activated, this, &GalleryWindow::copyFiles);
    connect(new QShortcut(QKeySequence::Delete, this), &QShortcut::activated, this, &GalleryWindow::deleteSelected);
    connect(new QShortcut(Qt::Key_Escape, this), &QShortcut::activated, this, &QWidget::close);

    m_empty = createLabel("galleryEmpty", m_contents);
    m_empty->setAlignment(Qt::AlignCenter);
    m_empty->setPalette(m_count->palette());
}

void GalleryWindow::updateInstances()
{
    const auto counts = m_filter->counts();
    const QString current = m_filter->instance();

    QList<const MinecraftInstance*> instances;
    for (int i = 0; i < APPLICATION->instances()->count(); ++i) {
        const auto* instance = APPLICATION->instances()->at(i);
        if (counts.contains(instance->id())) {
            instances.append(instance);
        }
    }
    std::ranges::sort(instances, [](const auto* a, const auto* b) { return a->name().localeAwareCompare(b->name()) < 0; });

    const int position = m_instances->verticalScrollBar()->value();
    bool found = false;
    {
        const QSignalBlocker blocker(m_instances);
        m_instances->clear();
        const auto add = [this, &counts, &current, &found](const QString& id, const QString& name, const QIcon& icon) {
            auto* item = new QListWidgetItem(icon, name, m_instances);
            item->setData(Qt::UserRole, id);
            item->setData(s_countRole, counts.value(id));
            item->setToolTip(name);
            if (id == current) {
                m_instances->setCurrentItem(item);
                found = true;
            }
        };
        add({}, tr("All instances"), Glyphs::pixmap("image", 20, ModernStyle::white(0.92), devicePixelRatioF()));
        for (const auto* instance : std::as_const(instances)) {
            add(instance->id(), instance->name(), APPLICATION->icons()->getIcon(instance->iconKey()));
        }
    }
    if (!found) {
        // the instance was deleted
        m_instances->setCurrentRow(0);
    }
    m_instances->verticalScrollBar()->setValue(position);
}

void GalleryWindow::updateDates()
{
    const QDate today = QDate::currentDate();
    switch (m_period->currentData().value<Period>()) {
        case Period::Any:
            m_filter->setDates({}, {});
            break;
        case Period::Today:
            m_filter->setDates(today, {});
            break;
        case Period::Week:
            m_filter->setDates(today.addDays(-6), {});
            break;
        case Period::Month:
            m_filter->setDates(today.addDays(-29), {});
            break;
        case Period::Year:
            m_filter->setDates(QDate(today.year(), 1, 1), {});
            break;
        case Period::Custom:
            // in any order
            m_filter->setDates(qMin(m_from->date(), m_to->date()), qMax(m_from->date(), m_to->date()));
            break;
    }
    m_grid->scrollToTop();
    updateInstances();
    updateLabels();
}

void GalleryWindow::updateLabels()
{
    if (m_instances->currentItem() != nullptr) {
        m_title->setText(m_instances->currentItem()->text());
    }
    const int count = m_filter->rowCount();
    const auto selected = m_grid->selectionModel()->selectedIndexes().size();
    if (selected > 1) {
        m_count->setText(tr("%1 selected").arg(QLocale().toString(selected)));
    } else {
        m_count->setText(count == 1 ? tr("1 screenshot") : tr("%1 screenshots").arg(QLocale().toString(count)));
    }
    // the dates need the space, and the sidebar also has the count
    m_count->setVisible(m_model->isReady() && (selected > 1 || m_customPeriod->isHidden()));
    m_grid->setVisible(count > 0);
    m_empty->setVisible(count == 0);
    if (!m_model->isReady()) {
        m_empty->clear();
    } else if (m_model->shots().isEmpty()) {
        m_empty->setText(tr("The screenshots that you take in the game show up here."));
    } else {
        m_empty->setText(tr("There are no screenshots in these dates."));
    }
}

QStringList GalleryWindow::selectedPaths() const
{
    QStringList result;
    auto indexes = m_grid->selectionModel()->selectedIndexes();
    std::ranges::sort(indexes);
    for (const auto& index : std::as_const(indexes)) {
        result.append(index.data(GalleryModel::PathRole).toString());
    }
    return result;
}

void GalleryWindow::showMenu(const QPoint& pos)
{
    const auto index = m_grid->indexAt(pos);
    if (!index.isValid()) {
        return;
    }
    QMenu menu(this);
    if (selectedPaths().size() == 1) {
        menu.addAction(tr("Open"), this, [this, index] { open(index); });
        menu.addAction(tr("Copy image"), this, &GalleryWindow::copyImage);
    }
    menu.addAction(selectedPaths().size() == 1 ? tr("Copy file") : tr("Copy files"), this, &GalleryWindow::copyFiles);
    menu.addAction(tr("Open folder"), this,
                   [path = index.data(GalleryModel::PathRole).toString()] { DesktopServices::openPath(QFileInfo(path).absolutePath()); });
    menu.addSeparator();
    menu.addAction(tr("Delete"), this, &GalleryWindow::deleteSelected);
    menu.exec(m_grid->viewport()->mapToGlobal(pos));
}

void GalleryWindow::open(const QModelIndex& index)
{
    DesktopServices::openPath(QFileInfo(index.data(GalleryModel::PathRole).toString()));
}

void GalleryWindow::copyImage()
{
    const auto paths = selectedPaths();
    if (paths.isEmpty()) {
        return;
    }
    const QImage image(paths.first());
    if (!image.isNull()) {
        QApplication::clipboard()->setImage(image);
    }
}

void GalleryWindow::copyFiles()
{
    QList<QUrl> urls;
    for (const auto& path : selectedPaths()) {
        urls.append(QUrl::fromLocalFile(path));
    }
    if (urls.isEmpty()) {
        return;
    }
    auto* mimeData = new QMimeData();
    mimeData->setUrls(urls);
    QApplication::clipboard()->setMimeData(mimeData);
}

void GalleryWindow::deleteSelected()
{
    const auto paths = selectedPaths();
    if (paths.isEmpty()) {
        return;
    }
    const QString text = paths.size() == 1
                             ? tr("Send this screenshot to the %1?").arg(GuiUtil::trashName())
                             : tr("Send %1 screenshots to the %2?").arg(QLocale().toString(paths.size()), GuiUtil::trashName());
    const auto response = CustomMessageBox::selectable(this, tr("Delete screenshots"), text, QMessageBox::Warning,
                                                       QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
                              ->exec();
    if (response != QMessageBox::Yes) {
        return;
    }
    // never deleted for good, not even when there is no trash
    qsizetype failed = 0;
    for (const auto& path : paths) {
        if (!FS::trash(path)) {
            ++failed;
        }
    }
    m_model->refresh();
    if (failed > 0) {
        CustomMessageBox::selectable(
            this, tr("Delete screenshots"),
            tr("%1 screenshots could not be sent to the %2.").arg(QLocale().toString(failed), GuiUtil::trashName()), QMessageBox::Warning)
            ->exec();
    }
}

void GalleryWindow::changeEvent(QEvent* event)
{
    // folders that did not exist can not be watched
    if (event->type() == QEvent::ActivationChange && isActiveWindow()) {
        m_model->refresh();
    }
    QWidget::changeEvent(event);
}

void GalleryWindow::closeEvent(QCloseEvent* event)
{
    APPLICATION->settings()->set("GalleryWindowGeometry", QString::fromUtf8(saveGeometry().toBase64()));
    event->accept();
}
