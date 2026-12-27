// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#include "Glyphs.h"

#include <QBuffer>
#include <QHash>
#include <QImageReader>
#include <QPixmapCache>

namespace {
// 24x24 outlines. Several of them are from Lucide (https://lucide.dev), ISC License, Copyright (c) Lucide Contributors.
const QString s_hexagon = QStringLiteral(
    "<path d='M21 16V8a2 2 0 0 0-1-1.73l-7-4a2 2 0 0 0-2 0l-7 4A2 2 0 0 0 3 8v8a2 2 0 0 0 1 1.73l7 4a2 2 0 0 0 2 0l7-4A2 2 0 0 0 21 16z'/>");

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
          s_hexagon + "<path d='M7.5 9.6h4'/><circle cx='14' cy='9.6' r='1.7'/><path d='M16.5 14.4h-4'/><circle cx='10' cy='14.4' r='1.7'/>" },
        { "more", "<path d='M5 12h.01'/><path d='M12 12h.01'/><path d='M19 12h.01'/>" },
        { "export",
          "<path d='M12 15V2'/><path d='m8 6 4-4 4 4'/><path d='M7.5 9.2 5 10.6A2 2 0 0 0 4 12.3v4.4a2 2 0 0 0 1 1.7l6 3.4a2 2 0 0 0 2 0l6-3.4a2 "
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
        { "minimize", "<path d='M5 12h14'/>" },
        { "maximize", "<rect x='5' y='5' width='14' height='14' rx='2.5'/>" },
        { "restore", "<rect x='4' y='8' width='12' height='12' rx='2.5'/><path d='M8.5 4H17a3 3 0 0 1 3 3v8.5'/>" },
        { "close", "<path d='M6 6l12 12'/><path d='M18 6 6 18'/>" },
    };
    return s_glyphs;
}
}  // namespace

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
        QByteArray svg = QStringLiteral(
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
