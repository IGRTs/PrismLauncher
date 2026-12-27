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
#include <QDialog>
#include <QEvent>
#include <QFile>
#include <QFontDatabase>
#include <QGroupBox>
#include <QMainWindow>
#include <QMenu>
#include <QObject>
#include <QStyleFactory>
#include <QTreeView>

#include "Application.h"
#include "HintOverrideProxyStyle.h"
#include "ui/modern/ModernStyle.h"
#include "ui/modern/WindowFrame.h"

namespace {
class ModernProxyStyle : public HintOverrideProxyStyle {
   public:
    using HintOverrideProxyStyle::HintOverrideProxyStyle;
    using HintOverrideProxyStyle::polish;

    QSize sizeFromContents(ContentsType type, const QStyleOption* option, const QSize& size, const QWidget* widget) const override
    {
        QSize result = HintOverrideProxyStyle::sizeFromContents(type, option, size, widget);
        // the style sheet would only apply a minimum height to some of the rows
        if (type == CT_ItemViewItem && qobject_cast<const QTreeView*>(widget) != nullptr) {
            result.setHeight(qMax(result.height(), 34));
        }
        return result;
    }

    void polish(QWidget* widget) override
    {
        HintOverrideProxyStyle::polish(widget);
        // needed for the rounded corners
        if ((qobject_cast<QMenu*>(widget) != nullptr || widget->inherits("QComboBoxPrivateContainer")) &&
            !widget->testAttribute(Qt::WA_WState_Created)) {
            widget->setWindowFlags(widget->windowFlags() | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint);
            widget->setAttribute(Qt::WA_TranslucentBackground);
        }
    }
};

/// Adapts the widgets of the application where the style sheet is not enough
class WidgetFilter : public QObject {
   public:
    using QObject::QObject;

    bool eventFilter(QObject* watched, QEvent* event) override
    {
        // sent right before the native window is shown; gives the dialogs the same title bar as the main window
        if (event->type() == QEvent::Show && !event->spontaneous() && watched->isWidgetType() && ModernStyle::isActive()) {
            auto* widget = static_cast<QWidget*>(watched);
            const bool supported = qobject_cast<QDialog*>(widget) != nullptr || qobject_cast<QMainWindow*>(widget) != nullptr;
            // the native file and color dialogs are not shown by Qt
            if (supported && widget->isWindow() && !widget->testAttribute(Qt::WA_DontShowOnScreen)) {
                WindowFrame::addTitleBar(widget);
            }
        }
        // the style sheet reserves the space of the title even if there is not any
        // checked again when shown, because the box can be polished before it receives its title
        if ((event->type() == QEvent::Polish || event->type() == QEvent::Show) && ModernStyle::isActive()) {
            auto* box = qobject_cast<QGroupBox*>(watched);
            const bool untitled = box != nullptr && box->title().isEmpty() && !box->isCheckable();
            if (box != nullptr && box->property("untitled").toBool() != untitled) {
                box->setProperty("untitled", untitled);
                box->style()->unpolish(box);
                box->style()->polish(box);
                QEvent styleChange(QEvent::StyleChange);
                QCoreApplication::sendEvent(box, &styleChange);
            }
        }
        return QObject::eventFilter(watched, event);
    }
};
}  // namespace

void ModernTheme::apply(bool initial)
{
    ITheme::apply(initial);
    qApp->setProperty(ModernStyle::ThemeProperty, true);

    static auto* s_widgetFilter = [] {
        auto* filter = new WidgetFilter(qApp);
        qApp->installEventFilter(filter);
        return filter;
    }();
    Q_UNUSED(s_widgetFilter)

    APPLICATION->setStyleSheet(QString());
    QApplication::setStyle(new ModernProxyStyle(QStyleFactory::create(qtTheme())));
    QApplication::setPalette(colorScheme());
    // installs the fonts of the system for some types of widgets, which are only removed by the font set below
    const QString styleSheet = appStyleSheet();
    APPLICATION->setStyleSheet(styleSheet);

    // Geist, with a medium style of weight 450
    // the other ones are for characters that it does not have
    static const int s_geist = QFontDatabase::addApplicationFont(":/modern/GeistLauncher.ttf");
    if (s_geist == -1) {
        qWarning() << "Unable to load the Geist font";
    }
    QFont font = QApplication::font();
    // 12.5 pixels at 100% scale; in points, because some widgets derive the size of their titles from it
    font.setPointSizeF(9.375);
    // slightly heavier than the regular style, because FreeType draws thinner strokes
    font.setWeight(QFont::Weight(450));
    // at 100% scale, hinting distorts the shapes of Geist
    font.setHintingPreference(QFont::PreferNoHinting);
    font.setStyleStrategy(QFont::PreferAntialias);
    font.setFamilies({ "Geist Launcher", "Geist", "Figtree", "SF Pro Display", "Segoe UI Variable", "Segoe UI", font.family() });
    QApplication::setFont(font);

    if (!initial) {
        // the widgets that already exist got their fonts back when the style sheet was replaced; update them
        APPLICATION->setStyleSheet(styleSheet);
    }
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
    QFile file(":/modern/theme.qss");
    if (!file.open(QFile::ReadOnly)) {
        return {};
    }
    const auto channels = [](const QColor& color) { return QString("%1, %2, %3").arg(color.red()).arg(color.green()).arg(color.blue()); };
    const QColor accent = ModernStyle::accent();
    const bool dark = ModernStyle::isAccentDark();
    QString sheet = QString::fromUtf8(file.readAll());
    sheet.replace("@accentHover@", accent.lighter(108).name());
    sheet.replace("@accentChannels@", channels(accent));
    sheet.replace("@accentLineChannels@", channels(ModernStyle::accentLine()));
    sheet.replace("@accent@", accent.name());
    sheet.replace("@onAccent@", ModernStyle::onAccent().name());
    // for the names of the images that are drawn over the accent color
    sheet.replace("@onAccentImage@", dark ? "-white" : "");
    return sheet;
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
    palette.setColor(QPalette::Link, ModernStyle::accentLine());
    palette.setColor(QPalette::Highlight, ModernStyle::accent());
    palette.setColor(QPalette::HighlightedText, ModernStyle::isAccentDark() ? Qt::white : Qt::black);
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
