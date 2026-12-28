// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#include "Glyphs.h"

#include <QApplication>
#include <QBuffer>
#include <QHash>
#include <QIconEngine>
#include <QImageReader>
#include <QPainter>
#include <QPalette>
#include <QPixmapCache>

namespace {
// 24x24 outlines. Several of them are from Lucide (https://lucide.dev), ISC License, Copyright (c) Lucide Contributors.
const QString s_hexagon = QStringLiteral(
    "<path d='M21 16V8a2 2 0 0 0-1-1.73l-7-4a2 2 0 0 0-2 0l-7 4A2 2 0 0 0 3 8v8a2 2 0 0 0 1 1.73l7 4a2 2 0 0 0 2 0l7-4A2 2 0 0 0 21 "
    "16z'/>");

const QHash<QString, QString>& glyphs()
{
    static const QHash<QString, QString> s_glyphs{
        { "news",
          "<path d='M15 18h-5'/><path d='M18 14h-8'/><path d='M4 22h16a2 2 0 0 0 2-2V4a2 2 0 0 0-2-2H8a2 2 0 0 0-2 2v16a2 2 0 0 1-4 "
          "0v-9a2 2 0 0 1 2-2h2'/><rect x='10' y='6' width='8' height='4' rx='1'/>" },
        { "help", "<circle cx='12' cy='12' r='10'/><path d='M9.09 9a3 3 0 0 1 5.83 1c0 2-3 3-3 3'/><path d='M12 17h.01'/>" },
        { "folder",
          "<path d='M20 20a2 2 0 0 0 2-2V8a2 2 0 0 0-2-2h-7.9a2 2 0 0 1-1.69-.9L9.6 3.9A2 2 0 0 0 7.93 3H4a2 2 0 0 0-2 2v13a2 2 0 0 0 2 "
          "2Z'/><path d='M2 10h20'/>" },
        { "sliders",
          "<path d='M2 6h11'/><path d='M19 6h3'/><circle cx='16' cy='6' r='2.6'/><path d='M2 12h3'/><path d='M11 12h11'/><circle cx='8' "
          "cy='12' r='2.6'/><path d='M2 18h11'/><path d='M19 18h3'/><circle cx='16' cy='18' r='2.6'/>" },
        { "update",
          "<path d='M12 13v8l-4-4'/><path d='m12 21 4-4'/><path d='M4.393 15.269A7 7 0 1 1 15.71 8h1.79a4.5 4.5 0 0 1 2.436 8.284'/>" },
        { "cat",
          "<path d='M12 5c.67 0 1.35.09 2 .26 1.78-2 5.03-2.84 6.42-2.26 1.4.58-.42 7-.42 7 .57 1.07 1 2.24 1 3.44C21 17.9 16.97 21 12 "
          "21s-9-3-9-7.56c0-1.25.5-2.4 1-3.44 0 0-1.89-6.42-.5-7 1.39-.58 4.72.23 6.5 2.23A9.04 9.04 0 0 1 12 5Z'/><path d='M8 "
          "14v.5'/><path d='M16 14v.5'/><path d='M11.25 16.25h1.5L12 17l-.75-.75Z'/>" },
        { "add", s_hexagon + "<path d='M12 8v8'/><path d='M8 12h8'/>" },
        { "kill", s_hexagon + "<path d='m9.2 9.2 5.6 5.6'/><path d='m14.8 9.2-5.6 5.6'/>" },
        { "edit",
          s_hexagon +
              "<path d='M7.5 9.6h4'/><circle cx='14' cy='9.6' r='1.7'/><path d='M16.5 14.4h-4'/><circle cx='10' cy='14.4' r='1.7'/>" },
        { "more", "<path d='M5 12h.01'/><path d='M12 12h.01'/><path d='M19 12h.01'/>" },
        { "export",
          "<path d='M12 15V2'/><path d='m8 6 4-4 4 4'/><path d='M7.5 9.2 5 10.6A2 2 0 0 0 4 12.3v4.4a2 2 0 0 0 1 1.7l6 3.4a2 2 0 0 0 2 "
          "0l6-3.4a2 "
          "2 0 0 0 1-1.7v-4.4a2 2 0 0 0-1-1.7l-2.5-1.4'/>" },
        { "copy",
          "<path d='M21 17.2v-4.6a1.6 1.6 0 0 0-.8-1.4l-4-2.3a1.6 1.6 0 0 0-1.6 0l-4 2.3a1.6 1.6 0 0 0-.8 1.4v4.6a1.6 1.6 0 0 0 .8 1.4l4 "
          "2.3a1.6 1.6 0 0 0 1.6 0l4-2.3a1.6 1.6 0 0 0 .8-1.4z'/><path d='m6.6 14.5-2.8-1.6a1.6 1.6 0 0 1-.8-1.4V6.8a1.6 1.6 0 0 1 "
          ".8-1.4l4-2.3a1.6 1.6 0 0 1 1.6 0l4 2.3a1.6 1.6 0 0 1 .7.9'/>" },
        { "shortcut", "<path d='m15 17 5-5-5-5'/><path d='M4 18v-2a4 4 0 0 1 4-4h12'/>" },
        { "delete",
          "<path d='M10 11v6'/><path d='M14 11v6'/><path d='M19 6v14a2 2 0 0 1-2 2H7a2 2 0 0 1-2-2V6'/><path d='M3 6h18'/><path d='M8 "
          "6V4a2 2 0 0 1 2-2h4a2 2 0 0 1 2 2v2'/>" },
        { "play", "<path fill='currentColor' d='M8 5.5v13l10.5-6.5z'/>" },
        { "chevron", "<path d='m6 9 6 6 6-6'/>" },
        { "info", "<circle cx='12' cy='12' r='10'/><path d='M12 16v-4'/><path d='M12 8h.01'/>" },
        { "alert", "<circle cx='12' cy='12' r='10'/><path d='M12 8v4'/><path d='M12 16h.01'/>" },
        { "plus", "<path d='M12 5v14'/><path d='M5 12h14'/>" },
        { "check", "<path d='m5 12.5 4.5 4.5L19 7.5'/>" },
        { "undo", "<path d='M9 14 4 9l5-5'/><path d='M4 9h10.5a5.5 5.5 0 0 1 0 11H11'/>" },
        { "chevron-up", "<path d='m6 15 6-6 6 6'/>" },
        { "minimize", "<path d='M5 12h14'/>" },
        { "maximize", "<rect x='5' y='5' width='14' height='14' rx='2.5'/>" },
        { "restore", "<rect x='4' y='8' width='12' height='12' rx='2.5'/><path d='M8.5 4H17a3 3 0 0 1 3 3v8.5'/>" },
        { "close", "<path d='M6 6l12 12'/><path d='M18 6 6 18'/>" },
        { "user", "<path d='M19 21v-2a4 4 0 0 0-4-4H9a4 4 0 0 0-4 4v2'/><circle cx='12' cy='7' r='4'/>" },
        { "arrow-right", "<path d='M5 12h14'/><path d='m13 6 6 6-6 6'/>" },
        { "panel", "<rect x='3' y='3' width='18' height='18' rx='2'/><path d='M15 3v18'/><path d='m10 15-3-3 3-3'/>" },
        { "ban", "<circle cx='12' cy='12' r='10'/><path d='m4.9 4.9 14.2 14.2'/>" },
        { "cape", "<path d='M8 3h8l3 17c-2 1.3-4.5 2-7 2s-5-.7-7-2z'/><path d='M8 3c0 2 1.8 3 4 3s4-1 4-3'/>" },
        { "cloud", "<path d='M17.5 19H9a7 7 0 1 1 6.71-9h1.79a4.5 4.5 0 1 1 0 9Z'/>" },
        { "palette",
          "<circle cx='13.5' cy='6.5' r='0.6'/><circle cx='17.2' cy='10.5' r='0.6'/><circle cx='8.5' cy='7.5' r='0.6'/><circle cx='6.5' "
          "cy='12.5' r='0.6'/><path d='M12 2C6.5 2 2 6.5 2 12s4.5 10 10 10c.93 0 1.65-.75 1.65-1.69 "
          "0-.44-.18-.84-.44-1.12-.29-.29-.44-.65-.44-1.13a1.64 1.64 0 0 1 1.67-1.67h2c3.05 0 5.55-2.5 5.55-5.55C21.97 6.01 17.46 2 12 "
          "2z'/>" },
        { "terminal", "<path d='m4 17 6-6-6-6'/><path d='M12 19h8'/>" },
        { "blocks",
          "<path d='M10 22V7a1 1 0 0 0-1-1H4a2 2 0 0 0-2 2v12a2 2 0 0 0 2 2h12a2 2 0 0 0 2-2v-5a1 1 0 0 0-1-1H2'/><rect x='14' y='2' "
          "width='8' height='8' rx='1'/>" },
        { "database", "<ellipse cx='12' cy='5' rx='9' ry='3'/><path d='M3 5v14a9 3 0 0 0 18 0V5'/><path d='M3 12a9 3 0 0 0 18 0'/>" },
        { "wrench",
          "<path d='M14.7 6.3a1 1 0 0 0 0 1.4l1.6 1.6a1 1 0 0 0 1.4 0l3.77-3.77a6 6 0 0 1-7.94 7.94l-6.91 6.91a2.12 2.12 0 0 "
          "1-3-3l6.91-6.91a6 6 0 0 1 7.94-7.94l-3.76 3.76z'/>" },
        { "coffee",
          "<path d='M10 2v2'/><path d='M14 2v2'/><path d='M6 2v2'/><path d='M16 8a1 1 0 0 1 1 1v8a4 4 0 0 1-4 4H7a4 4 0 0 1-4-4V9a1 1 0 0 "
          "1 1-1h14a4 4 0 1 1 0 8h-1'/>" },
        { "languages",
          "<path d='m5 8 6 6'/><path d='m4 14 6-6 2-3'/><path d='M2 5h12'/><path d='M7 2h1'/><path d='m22 22-5-10-5 10'/><path d='M14 "
          "18h6'/>" },
        { "file",
          "<path d='M15 2H6a2 2 0 0 0-2 2v16a2 2 0 0 0 2 2h12a2 2 0 0 0 2-2V7Z'/><path d='M14 2v4a2 2 0 0 0 2 2h4'/><path d='M16 "
          "13H8'/><path d='M16 17H8'/><path d='M10 9H8'/>" },
        { "pencil",
          "<path d='M21.17 6.81a1 1 0 0 0-3.99-3.99L3.84 16.17a2 2 0 0 0-.5.83l-1.32 4.35a.5.5 0 0 0 .62.62l4.35-1.32a2 2 0 0 0 "
          ".83-.5z'/><path d='m15 5 4 4'/>" },
        { "shield",
          "<path d='M20 13c0 5-3.5 7.5-7.66 8.95a1 1 0 0 1-.67-.01C7.5 20.5 4 18 4 13V6a1 1 0 0 1 1-1c2 0 4.5-1.2 6.24-2.72a1.17 1.17 0 0 "
          "1 1.52 0C14.51 3.81 17 5 19 5a1 1 0 0 1 1 1z'/>" },
        { "image",
          "<rect x='3' y='3' width='18' height='18' rx='2'/><circle cx='9' cy='9' r='2'/><path d='m21 15-3.09-3.09a2 2 0 0 0-2.82 0L6 "
          "21'/>" },
        { "camera",
          "<path d='M14.5 4h-5L7 7H4a2 2 0 0 0-2 2v9a2 2 0 0 0 2 2h16a2 2 0 0 0 2-2V9a2 2 0 0 0-2-2h-3l-2.5-3z'/><circle cx='12' cy='13' "
          "r='3'/>" },
        { "server",
          "<rect x='2' y='2' width='20' height='8' rx='2'/><rect x='2' y='14' width='20' height='8' rx='2'/><path d='M6 6h.01'/><path "
          "d='M6 18h.01'/>" },
        { "sun",
          "<circle cx='12' cy='12' r='4'/><path d='M12 2v2'/><path d='M12 20v2'/><path d='m4.93 4.93 1.41 1.41'/><path d='m17.66 17.66 "
          "1.41 1.41'/><path d='M2 12h2'/><path d='M20 12h2'/><path d='m6.34 17.66-1.41 1.41'/><path d='m19.07 4.93-1.41 1.41'/>" },
        { "globe", "<circle cx='12' cy='12' r='10'/><path d='M12 2a14.5 14.5 0 0 0 0 20 14.5 14.5 0 0 0 0-20'/><path d='M2 12h20'/>" },
        { "search", "<circle cx='11' cy='11' r='7'/><path d='m20 20-4-4'/>" },
        { "lock", "<rect x='3' y='11' width='18' height='11' rx='2'/><path d='M7 11V7a5 5 0 0 1 10 0v4'/>" },
        { "unlock", "<rect x='3' y='11' width='18' height='11' rx='2'/><path d='M7 11V7a5 5 0 0 1 9.9-1'/>" },
        { "link",
          "<path d='M10 13a5 5 0 0 0 7.54.54l3-3a5 5 0 0 0-7.07-7.07l-1.72 1.71'/><path d='M14 11a5 5 0 0 0-7.54-.54l-3 3a5 5 0 0 0 7.07 "
          "7.07l1.71-1.71'/>" },
        { "list",
          "<path d='M8 6h13'/><path d='M8 12h13'/><path d='M8 18h13'/><path d='M3 6h.01'/><path d='M3 12h.01'/><path d='M3 18h.01'/>" },
        { "swap", "<path d='M8 3 4 7l4 4'/><path d='M4 7h16'/><path d='m16 21 4-4-4-4'/><path d='M20 17H4'/>" },
        { "refresh", "<path d='M21 12a9 9 0 1 1-9-9c2.52 0 4.93 1 6.74 2.74L21 8'/><path d='M21 3v5h-5'/>" },
        { "arrow-up", "<path d='m5 12 7-7 7 7'/><path d='M12 19V5'/>" },
        { "arrow-down", "<path d='M12 5v14'/><path d='m19 12-7 7-7-7'/>" },
        { "download", "<path d='M12 4v11'/><path d='m7 10.500 5 5 5-5'/><path d='M5 20h14'/>" },
        { "duplicate",
          "<rect x='9' y='9' width='13' height='13' rx='2'/><path d='M5 15H4a2 2 0 0 1-2-2V4a2 2 0 0 1 2-2h9a2 2 0 0 1 2 2v1'/>" },
        { "sprout",
          "<path d='M7 20h10'/><path d='M10 20c5.5-2.5.8-6.4 3-10'/><path d='M9.5 9.4c1.1.8 1.8 2.2 2.3 3.7-2 "
          ".4-3.5.4-4.8-.3-1.2-.6-2.3-1.9-"
          "3-4.2 2.8-.5 4.4 0 5.5.8z'/><path d='M14.1 6a7 7 0 0 0-1.1 4c1.9-.1 3.3-.6 4.3-1.4 1-1 1.6-2.3 1.7-4.6-2.7.1-4 1-4.9 2z'/>" },
        { "box", s_hexagon + "<path d='M3.3 7 12 12l8.7-5'/><path d='M12 22V12'/>" },
    };
    return s_glyphs;
}

class GlyphEngine : public QIconEngine {
   public:
    GlyphEngine(QString name, std::function<QColor()> color) : m_name(std::move(name)), m_color(std::move(color)) {}

    void paint(QPainter* painter, const QRect& rect, QIcon::Mode mode, [[maybe_unused]] QIcon::State state) override
    {
        const int size = qMin(rect.width(), rect.height());
        painter->save();
        // the glyphs are opaque
        QColor color = m_color();
        painter->setOpacity(painter->opacity() * opacity(mode) * color.alphaF());
        color.setAlpha(255);
        painter->drawPixmap(QPointF(rect.x() + (rect.width() - size) / 2.0, rect.y() + (rect.height() - size) / 2.0),
                            Glyphs::pixmap(m_name, size, color, painter->device()->devicePixelRatioF()));
        painter->restore();
    }

    QPixmap pixmap(const QSize& size, QIcon::Mode mode, QIcon::State state) override
    {
        QPixmap result(size);
        result.fill(Qt::transparent);
        QPainter painter(&result);
        paint(&painter, QRect(QPoint(0, 0), size), mode, state);
        return result;
    }

    QIconEngine* clone() const override { return new GlyphEngine(m_name, m_color); }

   private:
    static qreal opacity(QIcon::Mode mode) { return mode == QIcon::Disabled ? 0.35 : 1; }

    QString m_name;
    std::function<QColor()> m_color;
};
}  // namespace

QIcon Glyphs::icon(const QString& name, std::function<QColor()> color)
{
    return QIcon(new GlyphEngine(name, std::move(color)));
}

QColor Glyphs::mutedColor()
{
    QColor color = QApplication::palette().color(QPalette::Text);
    color.setAlphaF(0.5F);
    return color;
}

QPixmap Glyphs::pixmap(const QString& name, int size, const QColor& color, qreal devicePixelRatio)
{
    const int pixels = qRound(size * devicePixelRatio);
    const QString key = QStringLiteral("glyph/%1/%2/%3").arg(name, QString::number(pixels), color.name(QColor::HexArgb));

    QPixmap result;
    if (!QPixmapCache::find(key, &result)) {
        // dots need a heavier stroke to be readable
        const QString strokeWidth = name == QLatin1String("more") ? QStringLiteral("3") : QStringLiteral("1.9");
        QString body = glyphs().value(name);
        body.replace(QLatin1String("currentColor"), color.name());
        QByteArray svg =
            QStringLiteral(
                "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' width='24' height='24'><g fill='none' stroke='%1' "
                "stroke-width='%2' stroke-linecap='round' stroke-linejoin='round'>%3</g></svg>")
                .arg(color.name(), strokeWidth, body)
                .toUtf8();
        QBuffer buffer(&svg);
        buffer.open(QIODevice::ReadOnly);
        QImageReader reader(&buffer, "svg");
        reader.setScaledSize(QSize(pixels, pixels));
        result = QPixmap::fromImage(reader.read());
        QPixmapCache::insert(key, result);
    }
    result.setDevicePixelRatio(devicePixelRatio);
    return result;
}
