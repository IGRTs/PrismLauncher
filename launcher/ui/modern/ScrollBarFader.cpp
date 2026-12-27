// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#include "ScrollBarFader.h"

#include <QEvent>
#include <QGraphicsOpacityEffect>
#include <QScrollBar>
#include <QStyle>

#include "ModernStyle.h"

namespace {
constexpr int s_idleMs = 2000;
constexpr int s_fadeInMs = 100;
constexpr int s_fadeOutMs = 300;
}  // namespace

void ScrollBarFader::attach(QScrollBar* bar)
{
    if (bar->findChild<ScrollBarFader*>(Qt::FindDirectChildrenOnly) == nullptr) {
        new ScrollBarFader(bar);
    }
}

ScrollBarFader::ScrollBarFader(QScrollBar* bar) : QObject(bar), m_bar(bar), m_effect(new QGraphicsOpacityEffect(bar))
{
    m_effect->setOpacity(1);
    // it is only needed while the bar is not opaque
    m_effect->setEnabled(false);
    bar->setGraphicsEffect(m_effect);

    m_idle.setSingleShot(true);
    m_idle.setInterval(s_idleMs);
    connect(&m_idle, &QTimer::timeout, this, &ScrollBarFader::rest);
    connect(&m_fade, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
        const qreal opacity = value.toReal();
        m_effect->setOpacity(opacity);
        m_effect->setEnabled(opacity < 1);
    });
    connect(bar, &QScrollBar::valueChanged, this, &ScrollBarFader::wake);
    bar->installEventFilter(this);
    m_idle.start();
}

bool ScrollBarFader::eventFilter(QObject* watched, QEvent* event)
{
    switch (event->type()) {
        case QEvent::Show:
        case QEvent::Enter:
        case QEvent::Leave:
        case QEvent::MouseMove:
        case QEvent::MouseButtonPress:
        case QEvent::MouseButtonRelease:
            wake();
            break;
        default:
            break;
    }
    return QObject::eventFilter(watched, event);
}

void ScrollBarFader::wake()
{
    fadeTo(1, s_fadeInMs);
    m_idle.start();
}

void ScrollBarFader::rest()
{
    // the other themes have scroll bars of their own
    if (!ModernStyle::isActive() || m_bar->isSliderDown() || m_bar->underMouse()) {
        m_idle.start();
        return;
    }
    fadeTo(0, s_fadeOutMs);
}

void ScrollBarFader::fadeTo(qreal opacity, int duration)
{
    const bool fading = m_fade.state() == QAbstractAnimation::Running;
    if (fading ? m_fade.endValue().toReal() == opacity : m_effect->opacity() == opacity) {
        return;
    }
    m_fade.stop();
    const bool animated = m_bar->isVisible() && m_bar->style()->styleHint(QStyle::SH_Widget_Animate, nullptr, m_bar) != 0;
    m_fade.setDuration(animated ? duration : 0);
    m_fade.setStartValue(m_effect->opacity());
    m_fade.setEndValue(opacity);
    m_fade.start();
}
