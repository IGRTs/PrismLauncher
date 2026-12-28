// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#include "SkinRender.h"

#include <QList>
#include <QVector3D>
#include <QtMath>
#include <algorithm>
#include <limits>

namespace {
// direction of the view
constexpr float s_turn = 28;
constexpr float s_pitch = 9;
// how far from the back is the end of the cape
constexpr float s_capeTilt = 6;
// pixels are averaged from this many samples in each direction
constexpr int s_samples = 3;

/// A side of a box. The vectors go from one texel to the next one.
struct Face {
    QVector3D origin;
    QVector3D across;
    QVector3D down;
    QRect texels;
    float light;
};

/// Units are texels, with y pointing down, z to the viewer and the origin between the feet and the head
struct Box {
    QVector3D position;
    QVector3D size;
    QPoint uv;
    QPoint outerUv;
    float outerGrowth;
    float tilt;
    QPointF pivot;
};

QList<Box> playerBoxes(bool slimArms)
{
    const float arm = slimArms ? 3 : 4;
    return {
        { { -4, 0, -4 }, { 8, 8, 8 }, { 0, 0 }, { 32, 0 }, 0.5F, 0, {} },
        { { -4, 8, -2 }, { 8, 12, 4 }, { 16, 16 }, { 16, 32 }, 0.25F, 0, {} },
        // the arms and the legs of the right and of the left side of the player
        { { -4 - arm, 8, -2 }, { arm, 12, 4 }, { 40, 16 }, { 40, 32 }, 0.25F, 4, { -4, 8 } },
        { { 4, 8, -2 }, { arm, 12, 4 }, { 32, 48 }, { 48, 48 }, 0.25F, -4, { 4, 8 } },
        { { -4, 20, -2 }, { 4, 12, 4 }, { 0, 16 }, { 0, 32 }, 0.25F, 1, { -2, 20 } },
        { { 0, 20, -2 }, { 4, 12, 4 }, { 16, 48 }, { 0, 48 }, 0.25F, -1, { 2, 20 } },
    };
}

/// Rotates to the view: x and y are on the picture, and z is how near it is
QVector3D project(const QVector3D& point, bool behind)
{
    const float turn = qDegreesToRadians(behind ? s_turn + 180 : s_turn);
    const float pitch = qDegreesToRadians(s_pitch);
    const float x = point.x() * qCos(turn) + point.z() * qSin(turn);
    const float z = -point.x() * qSin(turn) + point.z() * qCos(turn);
    return { x, static_cast<float>(point.y() * qCos(pitch) + z * qSin(pitch)),
             static_cast<float>(z * qCos(pitch) - point.y() * qSin(pitch)) };
}

/// From the corners at the start of the texture, at the end of its first row and at the end of its first column
Face makeFace(const QVector3D& origin, const QVector3D& right, const QVector3D& bottom, const QRect& texels, float light)
{
    return { origin, (right - origin) / static_cast<float>(texels.width()), (bottom - origin) / static_cast<float>(texels.height()), texels,
             light };
}

QList<Face> boxFaces(const Box& box, bool outer, bool facingAway, bool behind)
{
    const float growth = outer ? box.outerGrowth : 0;
    const QVector3D start = box.position - QVector3D(growth, growth, growth);
    const QVector3D end = box.position + box.size + QVector3D(growth, growth, growth);
    const QPoint uv = outer ? box.outerUv : box.uv;
    const int w = qRound(box.size.x());
    const int h = qRound(box.size.y());
    const int d = qRound(box.size.z());

    const auto place = [&box, behind](const QVector3D& point) {
        const float angle = qDegreesToRadians(box.tilt);
        const float x = point.x() - static_cast<float>(box.pivot.x());
        const float y = point.y() - static_cast<float>(box.pivot.y());
        return project({ static_cast<float>(box.pivot.x() + x * qCos(angle) - y * qSin(angle)),
                         static_cast<float>(box.pivot.y() + x * qSin(angle) + y * qCos(angle)), point.z() },
                       behind);
    };
    const auto face = [&](const QVector3D& corner, const QVector3D& right, const QVector3D& bottom, const QRect& texels, float light) {
        return makeFace(place(corner), place(right), place(bottom), texels.translated(uv), light);
    };

    const float x0 = start.x(), y0 = start.y(), z0 = start.z();
    const float x1 = end.x(), y1 = end.y(), z1 = end.z();
    // the front and the back, with the side that is seen together with each one
    const auto front = [&](float light, float sideLight) {
        return QList<Face>{ face({ x0, y0, z1 }, { x1, y0, z1 }, { x0, y1, z1 }, { d, d, w, h }, light),
                            face({ x0, y0, z0 }, { x0, y0, z1 }, { x0, y1, z0 }, { 0, d, d, h }, sideLight) };
    };
    const auto back = [&](float light, float sideLight) {
        return QList<Face>{ face({ x1, y0, z0 }, { x0, y0, z0 }, { x1, y1, z0 }, { 2 * d + w, d, w, h }, light),
                            face({ x1, y0, z1 }, { x1, y0, z0 }, { x1, y1, z1 }, { d + w, d, d, h }, sideLight) };
    };
    if (facingAway) {
        return (behind ? front(0.6F, 0.6F) : back(0.6F, 0.6F)) +
               QList<Face>{ face({ x0, y1, z0 }, { x1, y1, z0 }, { x0, y1, z1 }, { d + w, 0, w, d }, 0.55F) };
    }
    return (behind ? back(1, 0.76F) : front(1, 0.76F)) +
           QList<Face>{ face({ x0, y0, z0 }, { x1, y0, z0 }, { x0, y0, z1 }, { d, 0, w, d }, 1.06F) };
}

/// The sides of a cape that are seen from behind
QList<Face> capeFaces()
{
    const auto place = [](float x, float y, float z) {
        // it hangs from the shoulders, right behind the outer layer of the body
        const float angle = qDegreesToRadians(s_capeTilt);
        return project(
            { x, static_cast<float>(8 + y * qCos(angle) + z * qSin(angle)), static_cast<float>(-2.3 - y * qSin(angle) + z * qCos(angle)) },
            true);
    };
    return {
        makeFace(place(5, 0, -1), place(-5, 0, -1), place(5, 16, -1), { 1, 1, 10, 16 }, 1),
        makeFace(place(5, 0, 0), place(5, 0, -1), place(5, 16, 0), { 0, 1, 1, 16 }, 0.76F),
        makeFace(place(5, 0, 0), place(-5, 0, 0), place(5, 0, -1), { 1, 0, 10, 1 }, 1.06F),
    };
}

class Canvas {
   public:
    Canvas(QSize size, float scale, QPointF center)
        : m_image(size, QImage::Format_ARGB32_Premultiplied)
        , m_depth(static_cast<qsizetype>(size.width()) * size.height(), std::numeric_limits<float>::lowest())
        , m_scale(scale)
        , m_center(center)
    {
        m_image.fill(Qt::transparent);
    }

    void draw(const Face& face, const QImage& texture)
    {
        const float determinant = face.across.x() * face.down.y() - face.across.y() * face.down.x();
        if (qAbs(determinant) < 1e-4F) {
            return;
        }
        const auto columns = static_cast<float>(face.texels.width());
        const auto rows = static_cast<float>(face.texels.height());
        const QVector3D right = face.origin + face.across * columns;
        const QVector3D bottom = face.origin + face.down * rows;
        const QVector3D corner = right + face.down * rows;
        const auto [left, farRight] = std::minmax({ face.origin.x(), right.x(), bottom.x(), corner.x() });
        const auto [top, farBottom] = std::minmax({ face.origin.y(), right.y(), bottom.y(), corner.y() });
        const int fromX = qMax(0, qFloor(left * m_scale + m_center.x()));
        const int toX = qMin(m_image.width() - 1, qCeil(farRight * m_scale + m_center.x()));
        const int fromY = qMax(0, qFloor(top * m_scale + m_center.y()));
        const int toY = qMin(m_image.height() - 1, qCeil(farBottom * m_scale + m_center.y()));

        for (int y = fromY; y <= toY; ++y) {
            auto* line = reinterpret_cast<QRgb*>(m_image.scanLine(y));
            const float dy = static_cast<float>((y + 0.5 - m_center.y()) / m_scale) - face.origin.y();
            for (int x = fromX; x <= toX; ++x) {
                const float dx = static_cast<float>((x + 0.5 - m_center.x()) / m_scale) - face.origin.x();
                const float column = (dx * face.down.y() - dy * face.down.x()) / determinant;
                const float row = (dy * face.across.x() - dx * face.across.y()) / determinant;
                if (column < 0 || row < 0 || column >= columns || row >= rows) {
                    continue;
                }
                float& depth = m_depth[static_cast<qsizetype>(y) * m_image.width() + x];
                const float nearness = face.origin.z() + column * face.across.z() + row * face.down.z();
                if (nearness <= depth) {
                    continue;
                }
                const QRgb texel = texture.pixel(face.texels.x() + static_cast<int>(column), face.texels.y() + static_cast<int>(row));
                const int alpha = qAlpha(texel);
                if (alpha == 0) {
                    continue;
                }
                const auto mix = [&face, alpha](int source, int below) {
                    const int lit = qMin(255, qRound(static_cast<float>(source) * face.light));
                    return (lit * alpha + below * (255 - alpha)) / 255;
                };
                const QRgb below = line[x];
                line[x] = qRgba(mix(qRed(texel), qRed(below)), mix(qGreen(texel), qGreen(below)), mix(qBlue(texel), qBlue(below)),
                                alpha + qAlpha(below) * (255 - alpha) / 255);
                depth = nearness;
            }
        }
    }

    QImage image() const { return m_image; }

   private:
    QImage m_image;
    QList<float> m_depth;
    float m_scale;
    QPointF m_center;
};

QPixmap render(const QImage& texture, const QImage& cape, bool slimArms, bool behind, int height, qreal devicePixelRatio)
{
    if (texture.width() != 64 || texture.height() != 64) {
        return {};
    }
    const QImage skin = texture.convertToFormat(QImage::Format_ARGB32);
    const auto boxes = playerBoxes(slimArms);

    QList<Face> faces;
    const auto add = [&](bool outer, bool facingAway) {
        for (const auto& box : boxes) {
            faces += boxFaces(box, outer, facingAway, behind);
        }
    };
    // the outer layer may be translucent, so it goes over everything else
    add(false, false);
    add(true, true);
    add(true, false);
    const QList<Face> worn = cape.isNull() ? QList<Face>() : capeFaces();

    float top = std::numeric_limits<float>::max();
    float bottom = std::numeric_limits<float>::lowest();
    float side = 0;
    for (const auto& face : faces + worn) {
        for (const auto& across : { QVector3D(), face.across * static_cast<float>(face.texels.width()) }) {
            for (const auto& down : { QVector3D(), face.down * static_cast<float>(face.texels.height()) }) {
                const QVector3D corner = face.origin + across + down;
                top = qMin(top, corner.y());
                bottom = qMax(bottom, corner.y());
                side = qMax(side, qAbs(corner.x()));
            }
        }
    }

    const int pixelHeight = qRound(height * devicePixelRatio);
    const float scale = static_cast<float>(pixelHeight) / (bottom - top);
    // the player is in the middle, whatever the pose is
    const QSize size(2 * qCeil(side * scale), pixelHeight);
    const QSize sampled = size * s_samples;
    Canvas canvas(sampled, scale * s_samples, { sampled.width() / 2.0, -top * scale * s_samples });
    for (const auto& face : std::as_const(faces)) {
        canvas.draw(face, skin);
    }
    for (const auto& face : worn) {
        canvas.draw(face, cape);
    }

    QPixmap result = QPixmap::fromImage(canvas.image().scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
    result.setDevicePixelRatio(devicePixelRatio);
    return result;
}
}  // namespace

QPixmap SkinRender::player(const QImage& texture, bool slimArms, int height, qreal devicePixelRatio)
{
    return render(texture, {}, slimArms, false, height, devicePixelRatio);
}

QPixmap SkinRender::playerFromBehind(const QImage& texture, const QImage& cape, bool slimArms, int height, qreal devicePixelRatio)
{
    const bool valid = !capeBack(cape).isNull();
    return render(texture, valid ? cape.convertToFormat(QImage::Format_ARGB32) : QImage(), slimArms, true, height, devicePixelRatio);
}

QImage SkinRender::capeBack(const QImage& texture)
{
    constexpr QRect back(1, 1, 10, 16);
    return texture.rect().contains(back) ? texture.copy(back) : QImage();
}
