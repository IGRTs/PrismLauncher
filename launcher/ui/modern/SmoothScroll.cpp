// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#include "SmoothScroll.h"

#include <QAbstractItemView>
#include <QApplication>
#include <QScreen>
#include <QStyle>
#include <QWheelEvent>
#include <cmath>

#include "ScrollBarFader.h"

namespace {
// time that it takes to go through about two thirds of what is left
constexpr double s_easeMs = 65;
constexpr int s_notch = 120;
}  // namespace

SmoothScroll::SmoothScroll(QObject* parent) : QObject(parent)
{
    m_frames.setTimerType(Qt::PreciseTimer);
    connect(&m_frames, &QTimer::timeout, this, &SmoothScroll::advance);
}

bool SmoothScroll::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::Polish) {
        // these would only be able to move by whole items
        if (auto* view = qobject_cast<QAbstractItemView*>(watched); view != nullptr) {
            view->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        } else if (auto* scrollBar = qobject_cast<QScrollBar*>(watched); scrollBar != nullptr) {
            ScrollBarFader::attach(scrollBar);
        }
        return false;
    }
    if (event->type() != QEvent::Wheel || !watched->isWidgetType()) {
        return false;
    }
    auto* area = qobject_cast<QAbstractScrollArea*>(watched->parent());
    if (area == nullptr || area->viewport() != watched || !area->isEnabled()) {
        return false;
    }

    auto* wheel = static_cast<QWheelEvent*>(event);
    auto* bar = area->verticalScrollBar();
    const int delta = wheel->angleDelta().y();
    const bool notches = delta != 0 && delta % s_notch == 0 && wheel->angleDelta().x() == 0 && wheel->pixelDelta().isNull();
    // not of the area itself, because tree views always say no: for them it is about expanding the items
    const bool animated = bar->style()->styleHint(QStyle::SH_Widget_Animate, nullptr, bar) != 0;
    if (!notches || wheel->modifiers() != Qt::NoModifier || !animated) {
        m_motions.remove(bar);
        return false;
    }

    const auto found = m_motions.constFind(bar);
    const bool moving = found != m_motions.constEnd() && found->bar == bar && found->lastValue == bar->value();
    const double from = moving ? found->target : bar->value();
    // the same distance as without the animation
    const int step = qMin(QApplication::wheelScrollLines() * bar->singleStep(), bar->pageStep());
    const double distance = -static_cast<double>(delta) / s_notch * step;
    const double target = qBound<double>(bar->minimum(), from + distance, bar->maximum());
    if (target == bar->value()) {
        // at the end already, so let what is around it scroll
        m_motions.remove(bar);
        return moving;
    }

    m_motions.insert(bar, { bar, moving ? found->position : bar->value(), target, bar->value() });
    if (!m_frames.isActive()) {
        const auto* screen = area->screen();
        const double rate = screen != nullptr ? qBound(30.0, screen->refreshRate(), 240.0) : 60;
        m_frames.start(qMax(1, static_cast<int>(1000 / rate)));
        m_clock.start();
    }
    event->accept();
    return true;
}

void SmoothScroll::advance()
{
    const double elapsed = qMin<double>(m_clock.restart(), 50);
    const double share = 1 - std::exp(-elapsed / s_easeMs);

    // moving a scroll bar may load or remove things, which can change the list of motions
    const auto bars = m_motions.keys();
    for (auto* bar : bars) {
        const auto motion = m_motions.find(bar);
        if (motion == m_motions.end()) {
            continue;
        }
        if (motion->bar == nullptr || bar->value() != motion->lastValue || bar->isSliderDown()) {
            m_motions.erase(motion);
            continue;
        }
        motion->target = qBound<double>(bar->minimum(), motion->target, bar->maximum());
        motion->position += (motion->target - motion->position) * share;
        const bool arrived = std::abs(motion->target - motion->position) < 0.5;
        const int value = qRound(arrived ? motion->target : motion->position);
        motion->lastValue = value;
        if (arrived) {
            m_motions.erase(motion);
        }
        bar->setValue(value);
    }
    if (m_motions.isEmpty()) {
        m_frames.stop();
    }
}
