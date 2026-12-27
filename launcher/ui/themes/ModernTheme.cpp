// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#include "ModernTheme.h"

#include <QApplication>
#include <QMenu>
#include <QObject>
#include <QStyleFactory>

#include "Application.h"
#include "HintOverrideProxyStyle.h"
#include "ui/modern/ModernStyle.h"

namespace {
class ModernProxyStyle : public HintOverrideProxyStyle {
   public:
    using HintOverrideProxyStyle::HintOverrideProxyStyle;
    using HintOverrideProxyStyle::polish;

    void polish(QWidget* widget) override
    {
        HintOverrideProxyStyle::polish(widget);
        // needed for the rounded corners
        if (qobject_cast<QMenu*>(widget) != nullptr && !widget->testAttribute(Qt::WA_WState_Created)) {
            widget->setWindowFlags(widget->windowFlags() | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint);
            widget->setAttribute(Qt::WA_TranslucentBackground);
        }
    }
};
}  // namespace

void ModernTheme::apply(bool initial)
{
    ITheme::apply(initial);

    APPLICATION->setStyleSheet(QString());
    QApplication::setStyle(new ModernProxyStyle(QStyleFactory::create(qtTheme())));
    QApplication::setPalette(colorScheme());
    APPLICATION->setStyleSheet(appStyleSheet());

    // the first one installed is used
    QFont font = QApplication::font();
    font.setFamilies({ "Geist", "Figtree", "SF Pro Display", "Segoe UI Variable", "Segoe UI", font.family() });
    QApplication::setFont(font);
}

QString ModernTheme::id()
{
    return "modern";
}

QString ModernTheme::name()
{
    return QObject::tr("Modern");
}

QString ModernTheme::tooltip()
{
    return "";
}

bool ModernTheme::hasStyleSheet()
{
    return true;
}

QString ModernTheme::appStyleSheet()
{
    return QStringLiteral(R"(
QMenu {
    background-color: #262626;
    border: 1px solid rgba(255, 255, 255, 0.09);
    border-radius: 14px;
    padding: 5px;
}
QMenu::item {
    border-radius: 9px;
    padding: 7px 26px 7px 12px;
}
QMenu::icon {
    padding-left: 10px;
}
QMenu::item:selected {
    background-color: rgba(255, 255, 255, 0.1);
    color: white;
}
QMenu::item:disabled {
    background-color: transparent;
    color: rgba(255, 255, 255, 0.4);
}
QMenu::separator {
    background-color: rgba(255, 255, 255, 0.08);
    height: 1px;
    margin: 5px 10px;
}
QPushButton {
    background-color: rgba(255, 255, 255, 0.08);
    border: none;
    border-radius: 9px;
    min-width: 64px;
    padding: 7px 14px;
}
QPushButton:hover {
    background-color: rgba(255, 255, 255, 0.13);
}
QPushButton:pressed, QPushButton:checked {
    background-color: rgba(255, 255, 255, 0.2);
}
QPushButton:default {
    background-color: #96db59;
    color: #183008;
}
QPushButton:disabled {
    background-color: rgba(255, 255, 255, 0.04);
    color: rgba(255, 255, 255, 0.35);
}
QToolTip {
    background-color: #262626;
    border: 1px solid #3a3a3a;
    color: white;
    padding: 4px;
}
QScrollBar:vertical {
    background: transparent;
    margin: 0;
    width: 10px;
}
QScrollBar::handle:vertical {
    background: rgba(255, 255, 255, 0.12);
    border-radius: 3px;
    margin: 2px;
    min-height: 28px;
}
QScrollBar::handle:vertical:hover {
    background: rgba(255, 255, 255, 0.32);
}
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {
    height: 0;
}
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical {
    background: transparent;
}
)");
}

QPalette ModernTheme::colorScheme()
{
    QPalette palette;
    palette.setColor(QPalette::Window, QColor(32, 32, 32));
    palette.setColor(QPalette::WindowText, Qt::white);
    palette.setColor(QPalette::Base, QColor(25, 25, 25));
    palette.setColor(QPalette::AlternateBase, QColor(36, 36, 36));
    palette.setColor(QPalette::ToolTipBase, QColor(38, 38, 38));
    palette.setColor(QPalette::ToolTipText, Qt::white);
    palette.setColor(QPalette::Text, Qt::white);
    palette.setColor(QPalette::Button, QColor(46, 46, 46));
    palette.setColor(QPalette::ButtonText, Qt::white);
    palette.setColor(QPalette::BrightText, Qt::red);
    palette.setColor(QPalette::Link, ModernStyle::Accent);
    palette.setColor(QPalette::Highlight, ModernStyle::Accent);
    palette.setColor(QPalette::HighlightedText, Qt::black);
    palette.setColor(QPalette::PlaceholderText, Qt::darkGray);
    return fadeInactive(palette, fadeAmount(), fadeColor());
}

double ModernTheme::fadeAmount()
{
    return 0.5;
}

QColor ModernTheme::fadeColor()
{
    return { 32, 32, 32 };
}
