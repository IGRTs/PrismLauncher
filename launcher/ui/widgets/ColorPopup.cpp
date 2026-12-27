// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#include "ColorPopup.h"

#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLineEdit>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QScreen>
#include <QVBoxLayout>
#include <functional>

#include "ui/modern/ModernStyle.h"

namespace {
constexpr int s_margin = 14;
constexpr int s_handleRadius = 8;

void drawHandle(QPainter& painter, QPointF center, const QColor& color, bool focused)
{
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(ModernStyle::black(0.35), 4));
    painter.drawEllipse(center, s_handleRadius - 1.5, s_handleRadius - 1.5);
    painter.setBrush(color);
    painter.setPen(QPen(Qt::white, focused ? 3 : 2));
    painter.drawEllipse(center, s_handleRadius - 1.5, s_handleRadius - 1.5);
}

/// Reads "#rgb" and "#rrggbb", with or without the "#"
QColor parseCode(QString code)
{
    code.remove('#');
    return code.size() == 3 || code.size() == 6 ? QColor::fromString("#" + code) : QColor();
}

QWidget* createPreview(QWidget* parent)
{
    class Preview : public QWidget {
       public:
        using QWidget::QWidget;

       protected:
        void paintEvent(QPaintEvent* /*event*/) override
        {
            QPainter painter(this);
            painter.setRenderHint(QPainter::Antialiasing);
            painter.setPen(Qt::NoPen);
            painter.setBrush(palette().color(QPalette::Window));
            painter.drawEllipse(QRectF(rect()));
        }
    };
    return new Preview(parent);
}
}  // namespace

/// Common to the places where a handle is dragged
class ColorSlider : public QWidget {
   public:
    explicit ColorSlider(QWidget* parent) : QWidget(parent)
    {
        setFocusPolicy(Qt::StrongFocus);
        setCursor(Qt::CrossCursor);
    }

    std::function<void()> changed;

   protected:
    /// Position from 0 to 1 in each axis
    virtual void moveTo(QPointF position) = 0;
    virtual void step(QPoint direction) = 0;

    QRectF area() const { return QRectF(rect()).adjusted(s_handleRadius, s_handleRadius, -s_handleRadius, -s_handleRadius); }

    void mousePressEvent(QMouseEvent* event) override
    {
        if (event->button() == Qt::LeftButton) {
            drag(event->position());
        }
    }
    void mouseMoveEvent(QMouseEvent* event) override
    {
        if (event->buttons().testFlag(Qt::LeftButton)) {
            drag(event->position());
        }
    }
    void keyPressEvent(QKeyEvent* event) override
    {
        const int size = event->modifiers().testFlag(Qt::ShiftModifier) ? 10 : 1;
        switch (event->key()) {
            case Qt::Key_Left:
                step({ -size, 0 });
                break;
            case Qt::Key_Right:
                step({ size, 0 });
                break;
            case Qt::Key_Up:
                step({ 0, -size });
                break;
            case Qt::Key_Down:
                step({ 0, size });
                break;
            default:
                QWidget::keyPressEvent(event);
                return;
        }
        update();
        changed();
    }

   private:
    void drag(QPointF position)
    {
        const QRectF inner = area();
        moveTo({ qBound(0.0, (position.x() - inner.left()) / inner.width(), 1.0),
                 inner.height() > 0 ? qBound(0.0, (position.y() - inner.top()) / inner.height(), 1.0) : 0.0 });
        update();
        changed();
    }
};

/// Saturation from left to right, brightness from bottom to top
class ColorArea : public ColorSlider {
   public:
    explicit ColorArea(QWidget* parent) : ColorSlider(parent) { setFixedHeight(180); }

    qreal hue = 0;
    qreal saturation = 0;
    qreal value = 0;

    QColor color() const
    {
        return QColor::fromHsvF(static_cast<float>(hue), static_cast<float>(saturation), static_cast<float>(value)).toRgb();
    }

   protected:
    void moveTo(QPointF position) override
    {
        saturation = position.x();
        value = 1 - position.y();
    }
    void step(QPoint direction) override
    {
        saturation = qBound(0.0, saturation + direction.x() / 100.0, 1.0);
        value = qBound(0.0, value - direction.y() / 100.0, 1.0);
    }
    void paintEvent(QPaintEvent* /*event*/) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const QRectF inner = area();
        QLinearGradient horizontal(inner.topLeft(), inner.topRight());
        horizontal.setColorAt(0, Qt::white);
        horizontal.setColorAt(1, QColor::fromHsvF(static_cast<float>(hue), 1, 1));
        QLinearGradient vertical(inner.topLeft(), inner.bottomLeft());
        vertical.setColorAt(0, QColor(0, 0, 0, 0));
        vertical.setColorAt(1, Qt::black);
        painter.setPen(Qt::NoPen);
        for (const auto& gradient : { horizontal, vertical }) {
            painter.setBrush(gradient);
            painter.drawRoundedRect(inner, 8, 8);
        }
        drawHandle(painter, { inner.left() + saturation * inner.width(), inner.top() + (1 - value) * inner.height() }, color(), hasFocus());
    }
};

class HueStrip : public ColorSlider {
   public:
    explicit HueStrip(QWidget* parent) : ColorSlider(parent) { setFixedHeight(2 * s_handleRadius + 1); }

    qreal hue = 0;

   protected:
    void moveTo(QPointF position) override { hue = position.x(); }
    void step(QPoint direction) override { hue = qBound(0.0, hue + (direction.x() - direction.y()) / 360.0, 1.0); }
    void paintEvent(QPaintEvent* /*event*/) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const QRectF inner = area();
        QLinearGradient gradient(inner.topLeft(), inner.topRight());
        for (int i = 0; i <= 6; ++i) {
            gradient.setColorAt(i / 6.0, QColor::fromHsv(i * 60 % 360, 255, 255));
        }
        painter.setPen(Qt::NoPen);
        painter.setBrush(gradient);
        painter.drawRoundedRect(inner.adjusted(0, -5, 0, 5), 5, 5);
        drawHandle(painter, { inner.left() + hue * inner.width(), inner.center().y() }, QColor::fromHsvF(static_cast<float>(hue), 1, 1),
                   hasFocus());
    }
};

ColorDot::ColorDot(const QColor& color, QWidget* parent) : QAbstractButton(parent), m_color(color)
{
    setFixedSize(sizeHint());
    setAttribute(Qt::WA_Hover);
    setFocusPolicy(Qt::TabFocus);
    setCursor(Qt::PointingHandCursor);
}

void ColorDot::setCurrent(bool current)
{
    m_current = current;
    update();
}

void ColorDot::paintEvent([[maybe_unused]] QPaintEvent* event)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const QPointF center = QRectF(rect()).center();
    const QColor text = palette().color(QPalette::WindowText);
    const bool focused = hasFocus() && window()->testAttribute(Qt::WA_KeyboardFocusChange);
    if (m_current || focused) {
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(text, focused ? 2 : 1.5));
        painter.drawEllipse(center, 11, 11);
    }
    // the outline is for the colors that are close to the background
    QColor outline = text;
    outline.setAlphaF(0.2F);
    painter.setPen(QPen(outline, 1));
    painter.setBrush(m_color);
    const qreal radius = underMouse() && !m_current ? 9.5 : 8;
    painter.drawEllipse(center, radius, radius);
}

ColorPopup::ColorPopup(const QColor& color, QWidget* parent)
    : QFrame(parent, Qt::Popup | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint)
{
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_DeleteOnClose);

    m_area = new ColorArea(this);
    m_area->setAccessibleName(tr("Saturation and brightness"));
    m_hue = new HueStrip(this);
    m_hue->setAccessibleName(tr("Hue"));
    m_preview = createPreview(this);
    m_preview->setFixedSize(26, 26);
    m_code = new QLineEdit(this);
    m_code->setAccessibleName(tr("Color code"));
    m_code->setValidator(new QRegularExpressionValidator(QRegularExpression("\\s*#?[0-9A-Fa-f]{0,6}\\s*"), m_code));
    m_applyButton = new QPushButton(tr("Apply"), this);
    m_applyButton->setProperty("primary", true);

    auto* row = new QHBoxLayout();
    // aligned with the areas, which have space for their handles
    row->setContentsMargins(s_handleRadius, 0, s_handleRadius, 0);
    row->setSpacing(8);
    row->addWidget(m_preview);
    row->addWidget(m_code, 1);
    row->addWidget(m_applyButton);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(s_margin - s_handleRadius, s_margin - s_handleRadius, s_margin - s_handleRadius, s_margin);
    layout->setSpacing(6);
    layout->addWidget(m_area);
    layout->addWidget(m_hue);
    layout->addSpacing(4);
    layout->addLayout(row);

    m_area->changed = [this] {
        updateCode();
        updatePreview();
    };
    m_hue->changed = [this] {
        m_area->hue = m_hue->hue;
        m_area->update();
        updateCode();
        updatePreview();
    };
    connect(m_code, &QLineEdit::textEdited, this, [this](const QString& text) {
        const QColor typed = parseCode(text.trimmed());
        m_applyButton->setEnabled(typed.isValid());
        if (typed.isValid()) {
            setColor(typed);
        }
    });
    connect(m_applyButton, &QPushButton::clicked, this, &ColorPopup::accept);

    setColor(color);
    updateCode();
}

QColor ColorPopup::color() const
{
    // exactly what was typed, without the rounding of the conversion
    const QColor typed = parseCode(m_code->text().trimmed());
    return typed.isValid() ? typed : m_area->color();
}

void ColorPopup::setColor(const QColor& color)
{
    const QColor hsv = color.toHsv();
    // grays do not have a hue
    if (hsv.hsvHueF() >= 0) {
        m_hue->hue = hsv.hsvHueF();
        m_area->hue = m_hue->hue;
    }
    m_area->saturation = hsv.hsvSaturationF();
    m_area->value = hsv.valueF();
    m_area->update();
    m_hue->update();
    updatePreview();
}

void ColorPopup::updateCode()
{
    m_code->setText(m_area->color().name().toUpper());
    m_applyButton->setEnabled(true);
}

void ColorPopup::updatePreview()
{
    QPalette palette = m_preview->palette();
    palette.setColor(QPalette::Window, m_area->color());
    m_preview->setPalette(palette);
}

void ColorPopup::accept()
{
    const QColor chosen = color();
    close();
    emit colorChosen(chosen);
}

void ColorPopup::showBelow(const QWidget* widget)
{
    adjustSize();
    const QRect available = widget->screen()->availableGeometry();
    QPoint position = widget->mapToGlobal(QPoint(0, widget->height() + 4));
    if (position.y() + height() > available.bottom()) {
        position.setY(widget->mapToGlobal(QPoint()).y() - height() - 4);
    }
    position.setX(qBound(available.left(), position.x(), qMax(available.left(), available.right() - width())));
    move(position);
    show();
    m_area->setFocus();
}

void ColorPopup::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
        if (m_applyButton->isEnabled()) {
            accept();
        }
        return;
    }
    // closes with Esc
    QFrame::keyPressEvent(event);
}

void ColorPopup::paintEvent([[maybe_unused]] QPaintEvent* event)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const QColor text = palette().color(QPalette::WindowText);
    QColor outline = text;
    outline.setAlphaF(0.12F);
    painter.setPen(outline);
    painter.setBrush(ModernStyle::isActive() ? ModernStyle::SolidPopup : palette().color(QPalette::Window));
    painter.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 12, 12);
}
