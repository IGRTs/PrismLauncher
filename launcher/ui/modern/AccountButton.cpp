// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#include "AccountButton.h"

#include <QAction>
#include <QFrame>
#include <QMouseEvent>
#include <QPainter>
#include <QTimer>
#include <QVBoxLayout>
#include <QtMath>

#include "Glyphs.h"
#include "ModernStyle.h"

namespace {
constexpr int s_height = 54;
constexpr int s_rowHeight = 40;
constexpr int s_faceSize = 32;
constexpr int s_rowFaceSize = 26;
constexpr qreal s_radius = 16;

void drawFace(QPainter& painter, const QRectF& rect, const QPixmap& face, qreal radius)
{
    if (face.isNull()) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(ModernStyle::white(ModernStyle::ToneHover));
        painter.drawRoundedRect(rect, radius, radius);
        const int size = qRound(rect.width() * 0.6);
        painter.drawPixmap(rect.center() - QPointF(size, size) / 2,
                           Glyphs::pixmap("user", size, ModernStyle::white(0.6), painter.device()->devicePixelRatioF()));
        return;
    }
    // the pixels of the face keep their hard edges, while the corners are smooth
    QBrush brush(face);
    brush.setTransform(QTransform::fromScale(rect.width() / face.width(), rect.height() / face.height()) *
                       QTransform::fromTranslate(rect.x(), rect.y()));
    painter.save();
    painter.setRenderHint(QPainter::SmoothPixmapTransform, false);
    painter.setPen(Qt::NoPen);
    painter.setBrush(brush);
    painter.drawRoundedRect(rect, radius, radius);
    painter.restore();
}

void drawActiveAccount(QPainter& painter, const QWidget* widget, const QString& name, const QPixmap& face, bool expanded)
{
    constexpr int arrowSize = 15;
    const QRectF rect(0, widget->height() - s_height, widget->width(), s_height);
    drawFace(painter, { 12, rect.center().y() - s_faceSize / 2.0, s_faceSize, s_faceSize }, face, 9);
    painter.drawPixmap(
        QPointF(rect.right() - 14 - arrowSize, rect.center().y() - arrowSize / 2.0),
        Glyphs::pixmap(expanded ? "chevron" : "chevron-up", arrowSize, ModernStyle::white(0.65), widget->devicePixelRatioF()));

    QFont nameFont = widget->font();
    nameFont.setWeight(QFont::DemiBold);
    painter.setFont(nameFont);
    painter.setPen(ModernStyle::white(0.92));
    const QRectF nameRect = rect.adjusted(12 + s_faceSize + 11, 0, -14 - arrowSize - 8, 0);
    painter.drawText(nameRect, Qt::AlignLeft | Qt::AlignVCenter,
                     painter.fontMetrics().elidedText(name, Qt::ElideRight, qFloor(nameRect.width())));
}

void drawFocus(QPainter& painter, const QWidget* widget, qreal radius)
{
    if (widget->hasFocus() && widget->window()->testAttribute(Qt::WA_KeyboardFocusChange)) {
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(ModernStyle::white(0.8), 2));
        painter.drawRoundedRect(QRectF(widget->rect()).adjusted(1, 1, -1, -1), radius - 1, radius - 1);
    }
}

/// An action, with its glyph if it has one, or else its icon as the face of an account
class Row : public QToolButton {
   public:
    Row(const QAction* action, QWidget* parent) : QToolButton(parent), m_glyph(action->property("glyph").toString())
    {
        setAttribute(Qt::WA_Hover);
        setFixedHeight(s_rowHeight);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        setText(action->text().remove('&'));
        setEnabled(action->isEnabled());
        setCheckable(action->isCheckable());
        setChecked(action->isChecked());
        if (m_glyph.isEmpty()) {
            m_face = action->icon().pixmap(QSize(64, 64), 1.0);
        }
    }

   protected:
    void paintEvent([[maybe_unused]] QPaintEvent* event) override
    {
        constexpr int glyphSize = 17;
        constexpr int checkSize = 15;
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(ModernStyle::white(underMouse() ? ModernStyle::ToneHover : isChecked() ? ModernStyle::ToneRest : 0));
        painter.drawRoundedRect(rect(), 10, 10);

        const QRectF iconRect(8, (height() - s_rowFaceSize) / 2.0, s_rowFaceSize, s_rowFaceSize);
        if (m_glyph.isEmpty()) {
            drawFace(painter, iconRect, m_face, 7);
        } else {
            painter.drawPixmap(iconRect.center() - QPointF(glyphSize, glyphSize) / 2,
                               Glyphs::pixmap(m_glyph, glyphSize, ModernStyle::white(0.84), devicePixelRatioF()));
        }
        QRectF textRect = QRectF(rect()).adjusted(iconRect.right() + 10, 0, -10, 0);
        if (isChecked()) {
            textRect.adjust(0, 0, -checkSize - 6, 0);
            painter.drawPixmap(QPointF(width() - 10 - checkSize, (height() - checkSize) / 2.0),
                               Glyphs::pixmap("check", checkSize, ModernStyle::accentLine(), devicePixelRatioF()));
        }
        painter.setPen(ModernStyle::white(0.9));
        painter.drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter,
                         painter.fontMetrics().elidedText(text(), Qt::ElideRight, qFloor(textRect.width())));
        drawFocus(painter, this, 10);
    }

   private:
    QString m_glyph;
    QPixmap m_face;
};

/// Covers the button, with its contents at the bottom, so that it looks like the button has grown
class Expanded : public QFrame {
   public:
    Expanded(const QString& name, const QPixmap& face, QWidget* parent)
        : QFrame(parent, Qt::Popup | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint), m_name(name), m_face(face)
    {
        setAttribute(Qt::WA_DeleteOnClose);
        setAttribute(Qt::WA_TranslucentBackground);
        auto* rows = new QVBoxLayout(this);
        rows->setContentsMargins(6, 6, 6, s_height + 7);
        rows->setSpacing(2);
    }

   protected:
    void paintEvent([[maybe_unused]] QPaintEvent* event) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen(ModernStyle::white(0.1), 1));
        painter.setBrush(ModernStyle::SolidPopup);
        painter.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), s_radius, s_radius);
        painter.fillRect(QRectF(12, height() - s_height - 1, width() - 24, 1), ModernStyle::white(0.08));
        drawActiveAccount(painter, this, m_name, m_face, true);
    }

    void mouseReleaseEvent(QMouseEvent* event) override
    {
        if (rect().adjusted(0, height() - s_height, 0, 0).contains(event->position().toPoint())) {
            close();
        }
    }

   private:
    QString m_name;
    QPixmap m_face;
};
}  // namespace

AccountButton::AccountButton(QWidget* parent) : QToolButton(parent)
{
    setAttribute(Qt::WA_Hover);
    setFocusPolicy(Qt::TabFocus);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    connect(this, &QAbstractButton::clicked, this, &AccountButton::expand);
}

void AccountButton::setAccount(const QString& name, const QPixmap& face)
{
    setText(name);
    m_face = face;
    update();
}

void AccountButton::setActions(const QList<QAction*>& accounts, const QList<QAction*>& others)
{
    m_accounts = { accounts.begin(), accounts.end() };
    m_others = { others.begin(), others.end() };
}

QSize AccountButton::sizeHint() const
{
    return { 200, s_height };
}

void AccountButton::expand()
{
    auto* expanded = new Expanded(text(), m_face, this);
    auto* layout = static_cast<QVBoxLayout*>(expanded->layout());
    for (const auto& action : m_accounts + m_others) {
        if (action.isNull()) {
            continue;
        }
        auto* row = new Row(action, expanded);
        connect(row, &QAbstractButton::clicked, this, [this, expanded, action] {
            expanded->close();
            // the action may open a dialog, which has to wait until this has closed
            QTimer::singleShot(0, this, [action] {
                if (action != nullptr) {
                    action->trigger();
                }
            });
        });
        layout->addWidget(row);
    }
    expanded->setFixedWidth(width());
    expanded->adjustSize();
    expanded->move(mapToGlobal(QPoint(0, height() - expanded->height())));
    expanded->show();
}

void AccountButton::paintEvent([[maybe_unused]] QPaintEvent* event)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(ModernStyle::white(underMouse() || isDown() ? ModernStyle::ToneHover : ModernStyle::ToneRest));
    painter.drawRoundedRect(rect(), s_radius, s_radius);
    drawActiveAccount(painter, this, text(), m_face, false);
    drawFocus(painter, this, s_radius);
}
