// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#include "CardDelegate.h"

#include <QHeaderView>
#include <QHelpEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QToolTip>
#include <QTreeView>

#include "Glyphs.h"
#include "ModernStyle.h"

namespace {
constexpr int s_rowHeight = 56;
constexpr int s_margin = 9;
constexpr int s_markSize = 15;
constexpr int s_markGap = 5;
constexpr QSize s_switchSize{ 34, 20 };
constexpr int s_lockSize = 30;

QColor faded(QColor color, qreal alpha)
{
    color.setAlphaF(static_cast<float>(alpha));
    return color;
}

// there is a small space between the rows
QRect cardRect(const QRect& row)
{
    return row.adjusted(0, 1, 0, -1);
}
QRect pictureRect(const QRect& card)
{
    constexpr int size = CardDelegate::PictureSize;
    return { card.left() + s_margin, card.center().y() - size / 2 + 1, size, size };
}
QRect switchRect(const QRect& card)
{
    return { card.right() - 12 - s_switchSize.width(), card.center().y() - s_switchSize.height() / 2 + 1, s_switchSize.width(),
             s_switchSize.height() };
}
QRect lockRect(const QRect& card)
{
    return { switchRect(card).left() - 8 - s_lockSize, card.center().y() - s_lockSize / 2 + 1, s_lockSize, s_lockSize };
}
QRect markRect(const QRect& card, int number)
{
    return { pictureRect(card).right() + 12 + number * (s_markSize + s_markGap), card.center().y() + 4, s_markSize, s_markSize };
}
}  // namespace

CardDelegate::CardDelegate(QTreeView* view, int column, std::function<Card(const QModelIndex&)> card)
    : QStyledItemDelegate(view), m_view(view), m_card(std::move(card))
{
    // the delegate paints the background of the rows, see the style sheet too
    view->setProperty("cards", true);
    view->setItemDelegate(this);
    view->setAlternatingRowColors(false);
    view->setMouseTracking(true);
    view->setIndentation(0);
    view->setAllColumnsShowFocus(false);
    view->setHeaderHidden(true);
    view->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    view->setUniformRowHeights(true);
    for (int i = 0; i < view->model()->columnCount(); ++i) {
        view->setColumnHidden(i, i != column);
    }
    view->header()->setMinimumSectionSize(0);
    view->header()->setSectionResizeMode(column, QHeaderView::Stretch);
    view->viewport()->installEventFilter(this);
    // the card also has what is in the hidden columns
    connect(view->model(), &QAbstractItemModel::dataChanged, view->viewport(), [viewport = view->viewport()] { viewport->update(); });
}

QSize CardDelegate::sizeHint([[maybe_unused]] const QStyleOptionViewItem& option, [[maybe_unused]] const QModelIndex& index) const
{
    return { 0, s_rowHeight };
}

void CardDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    const Card card = m_card(index);
    const QColor text = option.palette.color(QPalette::Text);
    const QRect rect = cardRect(option.rect);
    const bool selected = option.state.testFlag(QStyle::State_Selected);
    const qreal ratio = painter->device()->devicePixelRatioF();
    const qreal opacity = card.enabled.value_or(true) ? 1 : 0.5;

    painter->save();
    painter->setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);

    // background
    painter->setPen(Qt::NoPen);
    if (card.warning) {
        painter->setBrush(faded(ModernStyle::Danger, 0.12));
        painter->drawRoundedRect(rect, 10, 10);
    }
    if (selected || option.state.testFlag(QStyle::State_MouseOver)) {
        painter->setBrush(faded(text, selected ? 0.1 : 0.05));
        painter->drawRoundedRect(rect, 10, 10);
    }
    if (selected) {
        painter->setBrush(Qt::NoBrush);
        painter->setPen(QPen(ModernStyle::accentLine(), 2));
        painter->drawRoundedRect(QRectF(rect).adjusted(1, 1, -1, -1), 9, 9);
        painter->setPen(Qt::NoPen);
    }

    // picture
    painter->setOpacity(opacity);
    const QRect picture = pictureRect(rect);
    painter->setBrush(faded(text, 0.06));
    painter->drawRoundedRect(picture, 8, 8);
    painter->save();
    QPainterPath clip;
    clip.addRoundedRect(picture, 8, 8);
    painter->setClipPath(clip);
    card.icon.paint(painter, picture);
    painter->restore();
    painter->setOpacity(1);

    // controls
    int right = rect.right() - 12;
    if (card.enabled.has_value()) {
        const bool hovered = m_hovered == index && m_hoveredPart == Part::Switch;
        const QRectF area = switchRect(rect);
        painter->setBrush(card.enabled.value() ? (hovered ? ModernStyle::accent().lighter(110) : ModernStyle::accent())
                                               : faded(text, hovered ? 0.3 : 0.2));
        painter->drawRoundedRect(area, area.height() / 2, area.height() / 2);
        constexpr qreal knob = 14;
        painter->setBrush(card.enabled.value() ? ModernStyle::onAccent() : QColor(Qt::white));
        painter->drawEllipse(QRectF(card.enabled.value() ? area.right() - 3 - knob : area.left() + 3, area.top() + 3, knob, knob));
        right = (card.locked.has_value() ? lockRect(rect).left() : switchRect(rect).left()) - 8;
    }
    if (card.locked.has_value()) {
        const bool locked = card.locked.value();
        const bool hovered = m_hovered == index && m_hoveredPart == Part::Lock;
        const QRect area = lockRect(rect);
        if (locked || hovered) {
            painter->setBrush(locked ? faded(ModernStyle::accentLine(), hovered ? 0.3 : 0.2) : faded(text, 0.1));
            painter->drawRoundedRect(area, 9, 9);
        }
        constexpr int glyph = 15;
        painter->setOpacity(locked || hovered ? 1 : 0.5);
        painter->drawPixmap(QPointF(area.left() + (area.width() - glyph) / 2.0, area.top() + (area.height() - glyph) / 2.0),
                            Glyphs::pixmap(locked ? QStringLiteral("lock") : QStringLiteral("unlock"), glyph,
                                           locked ? ModernStyle::accentLine() : text, ratio));
        painter->setOpacity(1);
    }
    if (!card.trailing.isEmpty()) {
        painter->setPen(faded(text, 0.6));
        painter->setFont(option.font);
        const int width = painter->fontMetrics().horizontalAdvance(card.trailing);
        painter->drawText(QRect(right - width, rect.top(), width + 1, rect.height()), Qt::AlignVCenter, card.trailing);
        right -= width + 12;
    }

    // texts
    painter->setOpacity(opacity);
    for (int i = 0; i < card.marks.size(); ++i) {
        const QRect area = markRect(rect, i);
        painter->drawPixmap(area.topLeft(), card.marks.at(i).icon.pixmap(area.size(), ratio));
    }
    const auto line = [painter, right](const QString& content, int left, int top) {
        const QFontMetrics metrics = painter->fontMetrics();
        painter->drawText(QRect(left, top, qMax(right - left, 0) + 1, metrics.height()), Qt::AlignLeft | Qt::AlignVCenter,
                          metrics.elidedText(content, Qt::ElideRight, qMax(right - left, 0)));
    };
    QFont titleFont = option.font;
    titleFont.setWeight(QFont::DemiBold);
    painter->setFont(titleFont);
    painter->setPen(text);
    line(card.title, picture.right() + 12, rect.center().y() - 1 - painter->fontMetrics().height());
    painter->setFont(option.font);
    painter->setPen(faded(text, 0.6));
    const QRect afterMarks = markRect(rect, static_cast<int>(card.marks.size()));
    line(card.details, afterMarks.left() + (card.marks.isEmpty() ? 0 : 3),
         afterMarks.top() + (afterMarks.height() - painter->fontMetrics().height()) / 2);
    painter->restore();
}

CardDelegate::Part CardDelegate::partAt(const QPoint& position, const QModelIndex& index) const
{
    if (!index.isValid()) {
        return Part::None;
    }
    const QRect rect = cardRect(m_view->visualRect(index));
    const Card card = m_card(index);
    if (card.enabled.has_value() && switchRect(rect).adjusted(-3, -5, 3, 5).contains(position)) {
        return Part::Switch;
    }
    if (card.locked.has_value() && lockRect(rect).contains(position)) {
        return Part::Lock;
    }
    return Part::None;
}

void CardDelegate::setHovered(const QModelIndex& index, Part part)
{
    if (m_hoveredPart != part || (part != Part::None && m_hovered != index)) {
        m_hovered = part == Part::None ? QModelIndex() : index;
        m_hoveredPart = part;
        m_view->viewport()->update();
    }
}

bool CardDelegate::eventFilter(QObject* watched, QEvent* event)
{
    if (watched != m_view->viewport()) {
        return QStyledItemDelegate::eventFilter(watched, event);
    }
    // the switch and the lock change only their row, without selecting it
    switch (event->type()) {
        case QEvent::MouseButtonPress:
        case QEvent::MouseButtonDblClick: {
            const auto* mouse = static_cast<QMouseEvent*>(event);
            const QModelIndex index = m_view->indexAt(mouse->position().toPoint());
            m_pressedPart = mouse->button() == Qt::LeftButton ? partAt(mouse->position().toPoint(), index) : Part::None;
            m_pressed = index;
            return m_pressedPart != Part::None;
        }
        case QEvent::MouseMove: {
            const auto* mouse = static_cast<QMouseEvent*>(event);
            const QModelIndex index = m_view->indexAt(mouse->position().toPoint());
            setHovered(index, partAt(mouse->position().toPoint(), index));
            return m_pressedPart != Part::None;
        }
        case QEvent::MouseButtonRelease: {
            const auto* mouse = static_cast<QMouseEvent*>(event);
            if (m_pressedPart == Part::None || mouse->button() != Qt::LeftButton) {
                return false;
            }
            const Part part = m_pressedPart;
            m_pressedPart = Part::None;
            const QModelIndex index = m_view->indexAt(mouse->position().toPoint());
            if (index.isValid() && m_pressed == index && partAt(mouse->position().toPoint(), index) == part) {
                if (part == Part::Switch) {
                    emit switchClicked(index);
                } else {
                    emit lockClicked(index);
                }
            }
            return true;
        }
        case QEvent::Leave:
            setHovered({}, Part::None);
            return false;
        default:
            return false;
    }
}

bool CardDelegate::helpEvent(QHelpEvent* event, QAbstractItemView* view, const QStyleOptionViewItem& option, const QModelIndex& index)
{
    if (event->type() != QEvent::ToolTip || !index.isValid()) {
        return QStyledItemDelegate::helpEvent(event, view, option, index);
    }
    const Card card = m_card(index);
    const QRect rect = cardRect(option.rect);
    QString text = card.toolTip;
    switch (partAt(event->pos(), index)) {
        case Part::Switch:
            text = card.enabled.value() ? tr("Disable") : tr("Enable");
            break;
        case Part::Lock:
            text = card.locked.value() ? tr("Unlock updates") : tr("Lock updates");
            break;
        case Part::None:
            for (int i = 0; i < card.marks.size(); ++i) {
                if (markRect(rect, i).adjusted(-2, -3, 2, 3).contains(event->pos())) {
                    text = card.marks.at(i).text;
                }
            }
            break;
    }
    QToolTip::showText(event->globalPos(), text, view);
    return true;
}
