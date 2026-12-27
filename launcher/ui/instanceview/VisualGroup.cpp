// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (C) 2022 Sefa Eyeoglu <contact@scrumplex.net>
 *  Copyright (C) 2023 Tayou <git@tayou.org>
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

#include "VisualGroup.h"

#include <QApplication>
#include <QDebug>
#include <QModelIndex>
#include <QPainter>
#include <QPainterPath>
#include <QtMath>
#include <utility>

#include "Application.h"

#include "InstanceList.h"
#include "InstanceView.h"
#include "icons/IconList.h"
#include "ui/modern/Glyphs.h"
#include "ui/modern/ModernStyle.h"

namespace {
constexpr int s_headerLeft = 14;
constexpr int s_headerRight = 10;
constexpr int s_headerSpacing = 9;
constexpr int s_arrowWidth = 11;
constexpr int s_thumbnailSize = 20;
constexpr int s_maxThumbnails = 4;
// below the last row; the items have some space below their text
constexpr int s_contentBottom = 6;
}  // namespace

VisualGroup::VisualGroup(QString text, InstanceView* view) : view(view), text(std::move(text)), collapsed(false) {}

VisualGroup::VisualGroup(const VisualGroup* other) : view(other->view), text(other->text), collapsed(other->collapsed) {}

void VisualGroup::update()
{
    auto temp_items = items();
    auto itemsPerRow = view->itemsPerRow();

    int numRows = qMax(1, qCeil((qreal)temp_items.size() / (qreal)itemsPerRow));
    rows = QList<VisualRow>(numRows);

    int maxRowHeight = 0;
    int positionInRow = 0;
    int currentRow = 0;
    int offsetFromTop = 0;
    for (auto item : temp_items) {
        if (positionInRow == itemsPerRow) {
            rows[currentRow].height = maxRowHeight;
            rows[currentRow].top = offsetFromTop;
            currentRow++;
            if (currentRow >= rows.size()) {
                currentRow = rows.size() - 1;
            }
            offsetFromTop += maxRowHeight + 5;
            positionInRow = 0;
            maxRowHeight = 0;
        }
        QStyleOptionViewItem viewItemOption;
        view->initViewItemOption(&viewItemOption);

        auto itemHeight = view->itemDelegate()->sizeHint(viewItemOption, item).height();
        if (itemHeight > maxRowHeight) {
            maxRowHeight = itemHeight;
        }
        rows[currentRow].items.append(item);
        positionInRow++;
    }
    rows[currentRow].height = maxRowHeight;
    rows[currentRow].top = offsetFromTop;
}

QPair<int, int> VisualGroup::positionOf(const QModelIndex& index) const
{
    int y = 0;
    for (auto& row : rows) {
        for (auto x = 0; x < row.items.size(); x++) {
            if (row.items[x] == index) {
                return qMakePair(x, y);
            }
        }
        y++;
    }
    qWarning() << "Item" << index.row() << index.data(Qt::DisplayRole).toString() << "not found in visual group" << text;
    return qMakePair(0, 0);
}

int VisualGroup::rowTopOf(const QModelIndex& index) const
{
    auto position = positionOf(index);
    return rows[position.second].top;
}

int VisualGroup::rowHeightOf(const QModelIndex& index) const
{
    auto position = positionOf(index);
    return rows[position.second].height;
}

VisualGroup::HitResults VisualGroup::hitScan(const QPoint& pos) const
{
    VisualGroup::HitResults results = VisualGroup::NoHit;
    int y_start = verticalPosition();
    int body_start = y_start + headerHeight();
    int body_end = y_start + totalHeight();
    int y = pos.y();
    // int x = pos.x();
    if (y < y_start) {
        results = VisualGroup::NoHit;
    } else if (y < body_start) {
        results = VisualGroup::HeaderHit;
        if (pos.x() >= view->m_leftMargin && pos.x() < view->viewport()->width() - view->m_rightMargin) {
            results |= VisualGroup::CheckboxHit;
        }
    } else if (y < body_end) {
        results |= VisualGroup::BodyHit;
    }
    return results;
}

void VisualGroup::drawHeader(QPainter* painter, const QStyleOptionViewItem& option, HeaderParts parts) const
{
    const QRect header(option.rect.left(), option.rect.top(), option.rect.width(), headerHeight());
    const qreal ratio = painter->device()->devicePixelRatioF();
    const QColor textColor = option.palette.color(QPalette::Active, QPalette::Text);
    QColor mutedColor = textColor;
    mutedColor.setAlphaF(0.6F);
    // of the header, without the pixel that QRect::center would leave out
    const qreal center = header.top() + header.height() / 2.0;

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setRenderHint(QPainter::SmoothPixmapTransform);

    // arrow, or the handle that shows that the group can be moved
    const qreal arrowCenter = header.left() + s_headerLeft + s_arrowWidth / 2.0;
    if (parts.testFlag(Handle)) {
        painter->setPen(Qt::NoPen);
        painter->setBrush(textColor);
        for (const int column : { -1, 1 }) {
            for (const int row : { -1, 0, 1 }) {
                painter->drawEllipse(QPointF(arrowCenter + column * 2.5, center + row * 4.5), 1.3, 1.3);
            }
        }
    } else {
        painter->setPen(QPen(mutedColor, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter->setBrush(Qt::NoBrush);
        if (isCollapsed()) {
            painter->drawPolyline(
                QPolygonF{ { arrowCenter - 2, center - 4 }, { arrowCenter + 2, center }, { arrowCenter - 2, center + 4 } });
        } else {
            painter->drawPolyline(
                QPolygonF{ { arrowCenter - 4, center - 2 }, { arrowCenter, center + 2 }, { arrowCenter + 4, center - 2 } });
        }
    }

    // from the end to the start, so that the name gets the space that is left
    int right = header.right() + 1 - s_headerRight;
    if (parts.testFlag(Buttons)) {
        for (const auto button : { MenuButton, AddButton }) {
            const QRect rect = buttonRect(header, button);
            const bool hovered = view->m_hoveredButton == button;
            const bool pressed = hovered && view->m_pressedButton == button;
            painter->setPen(Qt::NoPen);
            painter->setBrush(ModernStyle::white(pressed ? 0.08 : hovered ? ModernStyle::ToneActive : ModernStyle::ToneHover));
            painter->drawRoundedRect(rect, 8, 8);
            const QPixmap glyph = Glyphs::pixmap(button == AddButton ? "plus" : "more", 14, textColor, ratio);
            painter->drawPixmap(QRectF(rect.x() + 6, rect.y() + 6, 14, 14), glyph, QRectF(glyph.rect()));
            right = rect.left();
        }
        right -= s_headerSpacing;
    } else if (parts.testFlag(Thumbnails)) {
        const auto all = instances();
        const int shown = qMin(static_cast<int>(all.size()), s_maxThumbnails);
        if (all.size() > shown) {
            QFont font(QApplication::font());
            font.setPointSizeF(font.pointSizeF() * 0.92);
            painter->setFont(font);
            painter->setPen(mutedColor);
            const QString more = QStringLiteral("+%1").arg(all.size() - shown);
            const int width = QFontMetrics(font).horizontalAdvance(more);
            painter->drawText(QRect(right - width, header.top(), width + 1, header.height()), Qt::AlignVCenter | Qt::AlignLeft, more);
            right -= width + 7;
        }
        for (int i = shown - 1; i >= 0; --i) {
            const QRect rect(right - s_thumbnailSize, qRound(center - s_thumbnailSize / 2.0), s_thumbnailSize, s_thumbnailSize);
            QPainterPath rounded;
            rounded.addRoundedRect(rect, 5, 5);
            painter->save();
            painter->setClipPath(rounded, Qt::IntersectClip);
            // the icons have a transparent border around them
            all[i].data(Qt::DecorationRole).value<QIcon>().paint(painter, rect);
            painter->restore();
            right = rect.left() - 5;
        }
        right -= s_headerSpacing - 5;
    }

    int left = header.left() + s_headerLeft + s_arrowWidth + s_headerSpacing;
    const QString& iconKey = APPLICATION->instances()->getGroupIconKey(text);
    if (!iconKey.isEmpty()) {
        constexpr int size = 18;
        APPLICATION->icons()->getIcon(iconKey).paint(painter, QRect(left, qRound(center - size / 2.0), size, size));
        left += size + 7;
    }

    QFont font(QApplication::font());
    const QString number = QString::number(count());
    const int numberWidth = QFontMetrics(font).horizontalAdvance(number);
    QFont nameFont = font;
    nameFont.setWeight(QFont::DemiBold);
    const QFontMetrics nameMetrics(nameFont);
    const QString name = nameMetrics.elidedText(text.isEmpty() ? QObject::tr("Ungrouped") : text, Qt::ElideRight,
                                                qMax(0, right - left - s_headerSpacing - numberWidth));
    const int nameWidth = nameMetrics.horizontalAdvance(name);
    painter->setPen(textColor);
    painter->setFont(nameFont);
    painter->drawText(QRect(left, header.top(), nameWidth + 2, header.height()), Qt::AlignVCenter | Qt::AlignLeft, name);
    painter->setPen(mutedColor);
    painter->setFont(font);
    painter->drawText(QRect(left + nameWidth + s_headerSpacing, header.top(), numberWidth + 2, header.height()),
                      Qt::AlignVCenter | Qt::AlignLeft, number);

    painter->restore();
}

QRect VisualGroup::buttonRect(const QRect& header, Button button)
{
    constexpr int size = 26;
    constexpr int spacing = 4;
    const int fromEnd = button == MenuButton ? 0 : 1;
    return { header.right() + 1 - s_headerRight - size - fromEnd * (size + spacing), header.top() + (headerHeight() - size) / 2, size,
             size };
}

QList<QModelIndex> VisualGroup::instances() const
{
    QList<QModelIndex> all;
    for (const auto& row : rows) {
        all.append(row.items);
    }
    return all;
}

int VisualGroup::count() const
{
    int count = 0;
    for (const auto& row : rows) {
        count += row.size();
    }
    return count;
}

bool VisualGroup::isCollapsed() const
{
    return collapsed || view->m_movingGroup;
}

int VisualGroup::totalHeight() const
{
    return isCollapsed() ? headerHeight() : contentTop() + contentHeight() + s_contentBottom;
}

int VisualGroup::headerHeight()
{
    return 42;
}

int VisualGroup::contentTop()
{
    // the items have some space above their icon
    return headerHeight() - 4;
}

int VisualGroup::contentHeight() const
{
    if (isCollapsed()) {
        return 0;
    }
    auto last = rows[numRows() - 1];
    return last.top + last.height;
}

int VisualGroup::numRows() const
{
    return (int)rows.size();
}

int VisualGroup::verticalPosition() const
{
    return m_verticalPosition;
}

QList<QModelIndex> VisualGroup::items() const
{
    QList<QModelIndex> indices;
    for (int i = 0; i < view->model()->rowCount(); ++i) {
        const QModelIndex index = view->model()->index(i, 0);
        if (index.data(InstanceViewRoles::GroupRole).toString() == text) {
            indices.append(index);
        }
    }
    return indices;
}
