// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#include "VersionList.h"

#include <QComboBox>
#include <QDateTime>
#include <QLocale>
#include <QPainter>
#include <QStyledItemDelegate>

#include "ui/modern/Glyphs.h"
#include "ui/modern/ModernStyle.h"
#include "ui/modern/VersionBadge.h"

namespace {
constexpr int s_rowHeight = 54;
constexpr int s_margin = 10;

QColor faded(QColor color, qreal alpha)
{
    color.setAlphaF(static_cast<float>(alpha));
    return color;
}

class VersionDelegate : public QStyledItemDelegate {
   public:
    VersionDelegate(std::function<const ModPlatform::IndexedVersion*(int)> version, QObject* parent)
        : QStyledItemDelegate(parent), m_version(std::move(version))
    {}

    void setInstalledVersion(const QVariant& id) { m_installed = id; }

    QSize sizeHint([[maybe_unused]] const QStyleOptionViewItem& option, [[maybe_unused]] const QModelIndex& index) const override
    {
        return { 0, s_rowHeight };
    }

    bool helpEvent(QHelpEvent* event, QAbstractItemView* view, const QStyleOptionViewItem& option, const QModelIndex& index) override
    {
        // the text of the item is the complete name
        view->setToolTip(index.isValid() ? index.data().toString() : QString());
        return QStyledItemDelegate::helpEvent(event, view, option, index);
    }

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        const QColor text = option.palette.color(QPalette::Text);
        const QRectF row = QRectF(option.rect).adjusted(0, 1, 0, -1);
        const bool selected = option.state.testFlag(QStyle::State_Selected);

        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        const auto* version = m_version(index.data(Qt::UserRole).toInt());
        if (version == nullptr) {
            painter->setPen(faded(text, 0.6));
            painter->drawText(row, Qt::AlignCenter, index.data().toString());
            painter->restore();
            return;
        }

        if (selected || option.state.testFlag(QStyle::State_MouseOver)) {
            painter->setPen(Qt::NoPen);
            painter->setBrush(faded(text, selected ? 0.1 : 0.05));
            painter->drawRoundedRect(row, 10, 10);
        }
        if (selected) {
            painter->setBrush(Qt::NoBrush);
            painter->setPen(QPen(ModernStyle::accentLine(), 2));
            painter->drawRoundedRect(row.adjusted(1, 1, -1, -1), 9, 9);
        }

        constexpr int size = VersionBadge::Size;
        const QRectF badge(row.left() + s_margin, row.center().y() - size / 2.0, size, size);
        VersionBadge::paint(*painter, badge, version->versionType, option.font);

        QRectF rest = row.adjusted(badge.right() - row.left() + 10, 0, -s_margin, 0);
        if (m_installed.isValid() && version->fileId == m_installed) {
            constexpr int glyph = 12;
            const QString installed = VersionList::tr("Installed");
            QFont small = option.font;
            small.setPointSizeF(small.pointSizeF() * 0.92);
            small.setWeight(QFont::DemiBold);
            painter->setFont(small);
            const int width = 8 + glyph + 5 + painter->fontMetrics().horizontalAdvance(installed) + 9;
            const QRectF pill(rest.right() - width, row.center().y() - 11, width, 22);
            painter->setPen(Qt::NoPen);
            painter->setBrush(ModernStyle::accent());
            painter->drawRoundedRect(pill, 8, 8);
            painter->drawPixmap(QPointF(pill.left() + 8, pill.center().y() - glyph / 2.0),
                                Glyphs::pixmap("check", glyph, ModernStyle::onAccent(), painter->device()->devicePixelRatioF()));
            painter->setPen(ModernStyle::onAccent());
            painter->drawText(pill.adjusted(8 + glyph + 5, 0, 0, 0), Qt::AlignLeft | Qt::AlignVCenter, installed);
            rest.setRight(pill.left() - 8);
        }

        QFont nameFont = option.font;
        nameFont.setWeight(QFont::DemiBold);
        painter->setFont(nameFont);
        painter->setPen(text);
        const auto line = [painter, &rest](const QString& content, Qt::Alignment alignment, const QRectF& area) {
            painter->drawText(area, Qt::AlignLeft | alignment,
                              painter->fontMetrics().elidedText(content, Qt::ElideRight, qFloor(rest.width())));
        };
        line(VersionList::shortName(*version), Qt::AlignBottom, QRectF(rest.left(), row.top(), rest.width(), row.height() / 2 + 1));
        painter->setFont(option.font);
        painter->setPen(faded(text, 0.55));
        QStringList details{ VersionList::dateOf(*version), version->versionType.isValid() ? version->versionType.toString() : QString() };
        details.removeAll(QString());
        line(details.join(QStringLiteral(" \u00b7 ")), Qt::AlignTop,
             QRectF(rest.left(), row.center().y() + 2, rest.width(), row.height() / 2 - 2));
        painter->restore();
    }

   private:
    std::function<const ModPlatform::IndexedVersion*(int)> m_version;
    QVariant m_installed;
};
}  // namespace

VersionList::VersionList(QComboBox* versions, std::function<const ModPlatform::IndexedVersion*(int)> version, QWidget* parent)
    : QListView(parent), m_versions(versions)
{
    setItemDelegate(new VersionDelegate(std::move(version), this));
    setModel(versions->model());
    setMouseTracking(true);
    setEditTriggers(QAbstractItemView::NoEditTriggers);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    connect(versions, &QComboBox::currentIndexChanged, this, &VersionList::synchronize);
    synchronize();
}

void VersionList::setInstalledVersion(const QVariant& id)
{
    static_cast<VersionDelegate*>(itemDelegate())->setInstalledVersion(id);
    viewport()->update();
}

QString VersionList::shortName(const ModPlatform::IndexedVersion& version)
{
    return version.versionNumber.isEmpty() ? version.version : version.versionNumber;
}

QString VersionList::dateOf(const ModPlatform::IndexedVersion& version)
{
    const auto date = QDateTime::fromString(version.date, Qt::ISODateWithMs);
    return date.isValid() ? QLocale().toString(date.toLocalTime().date(), QLocale::ShortFormat) : QString();
}

void VersionList::synchronize()
{
    const QModelIndex index = model()->index(m_versions->currentIndex(), 0);
    if (index.isValid() && index != currentIndex()) {
        setCurrentIndex(index);
        scrollTo(index, QAbstractItemView::PositionAtCenter);
    }
}

void VersionList::currentChanged(const QModelIndex& current, const QModelIndex& previous)
{
    QListView::currentChanged(current, previous);
    if (current.isValid() && current.row() != m_versions->currentIndex()) {
        m_versions->setCurrentIndex(current.row());
    }
}
