// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#include "WindowFrame.h"

#include <QEvent>
#include <QHBoxLayout>
#include <QOperatingSystemVersion>
#include <QWidget>
#include <QWindow>

#include "ModernButton.h"
#include "ModernStyle.h"

#ifdef Q_OS_WIN
// the DWM headers need the GDI types
#undef NOGDI
#include <windows.h>
#include <windowsx.h>

#include <dwmapi.h>
#include <qpa/qplatformwindow_p.h>
#endif

namespace {
constexpr const char* s_dragAreaProperty = "windowDragArea";

#ifdef Q_OS_WIN
int resizeBorder(HWND hwnd)
{
    const UINT dpi = GetDpiForWindow(hwnd);
    return GetSystemMetricsForDpi(SM_CYSIZEFRAME, dpi) + GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
}
#endif
}  // namespace

WindowFrame::WindowFrame(QWidget* window) : QObject(window), m_window(window)
{
#ifdef Q_OS_WIN
    // DWMWA_SYSTEMBACKDROP_TYPE is available since 22H2
    m_custom = QOperatingSystemVersion::current() >= QOperatingSystemVersion(QOperatingSystemVersion::Windows, 10, 0, 22621);
#endif
    if (!m_custom) {
        return;
    }

    window->setAttribute(Qt::WA_TranslucentBackground);
    window->installEventFilter(this);

    m_captionButtons = new QWidget(window);
    auto* layout = new QHBoxLayout(m_captionButtons);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(2);

    auto addButton = [this, layout](const QString& glyph, const QString& name) {
        auto* button = new ModernButton(glyph, m_captionButtons);
        button->setTileSize({ 28, 28 });
        button->setRadius(8);
        button->setGlyphSize(14);
        button->setFlat(true);
        button->setFocusPolicy(Qt::NoFocus);
        button->setAccessibleName(name);
        layout->addWidget(button);
        return button;
    };

    auto* minimize = addButton("minimize", tr("Minimize"));
    connect(minimize, &QToolButton::clicked, window, &QWidget::showMinimized);
    // its mouse events are handled in nativeEvent
    m_maximizeButton = addButton("maximize", tr("Maximize"));
    auto* close = addButton("close", tr("Close"));
    close->setHoverColor(QColor(196, 43, 28));
    connect(close, &QToolButton::clicked, window, &QWidget::close);
}

void WindowFrame::setDragArea(QWidget* widget)
{
    widget->setProperty(s_dragAreaProperty, true);
}

void WindowFrame::updateMaximizeGlyph()
{
    m_maximizeButton->setGlyph(m_window->isMaximized() ? "restore" : "maximize");
}

bool WindowFrame::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::WindowStateChange) {
        updateMaximizeGlyph();
    }
    return QObject::eventFilter(watched, event);
}

#ifdef Q_OS_WIN
void WindowFrame::attach()
{
    if (!m_custom) {
        return;
    }
    auto* hwnd = reinterpret_cast<HWND>(m_window->winId());

    const BOOL dark = TRUE;
    DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
    // the backdrop is only drawn where the frame is
    const MARGINS margins{ -1, -1, -1, -1 };
    DwmExtendFrameIntoClientArea(hwnd, &margins);
    const DWM_SYSTEMBACKDROP_TYPE backdrop = DWMSBT_MAINWINDOW;
    DwmSetWindowAttribute(hwnd, DWMWA_SYSTEMBACKDROP_TYPE, &backdrop, sizeof(backdrop));

    // DWM would draw its own buttons under ours; Alt+F4 and the taskbar do not depend on this style
    SetWindowLongPtrW(hwnd, GWL_STYLE, GetWindowLongPtrW(hwnd, GWL_STYLE) & ~static_cast<LONG_PTR>(WS_SYSMENU));

    // Tell Qt that there is no title bar, so that it converts between frame and content geometry correctly
    if (auto* native = m_window->windowHandle()->nativeInterface<QNativeInterface::Private::QWindowsWindow>()) {
        RECT frame{};
        AdjustWindowRectExForDpi(&frame, static_cast<DWORD>(GetWindowLongPtrW(hwnd, GWL_STYLE)), FALSE,
                                 static_cast<DWORD>(GetWindowLongPtrW(hwnd, GWL_EXSTYLE)), GetDpiForWindow(hwnd));
        native->setCustomMargins(QMargins(0, frame.top, 0, 0));
    }
    SetWindowPos(hwnd, nullptr, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

bool WindowFrame::nativeEvent(void* message, qintptr* result)
{
    if (!m_custom) {
        return false;
    }
    const auto* msg = static_cast<MSG*>(message);
    HWND hwnd = msg->hwnd;

    switch (msg->message) {
        case WM_NCCALCSIZE: {
            if (msg->wParam == FALSE || m_window->isFullScreen()) {
                return false;
            }
            // keep the native borders, except for the one at the top
            auto* params = reinterpret_cast<NCCALCSIZE_PARAMS*>(msg->lParam);
            const LONG top = params->rgrc[0].top;
            const LRESULT defaultResult = DefWindowProcW(hwnd, msg->message, msg->wParam, msg->lParam);
            // a maximized window extends beyond the screen by the size of its border
            params->rgrc[0].top = top + (IsZoomed(hwnd) ? resizeBorder(hwnd) : 0);
            *result = defaultResult;
            return true;
        }
        case WM_NCHITTEST: {
            const LRESULT defaultResult = DefWindowProcW(hwnd, msg->message, msg->wParam, msg->lParam);
            if (defaultResult != HTCLIENT && defaultResult != HTCAPTION && defaultResult != HTTOP && defaultResult != HTSYSMENU &&
                defaultResult != HTMINBUTTON && defaultResult != HTMAXBUTTON && defaultResult != HTCLOSE) {
                *result = defaultResult;
                return true;
            }
            POINT native{ GET_X_LPARAM(msg->lParam), GET_Y_LPARAM(msg->lParam) };
            ScreenToClient(hwnd, &native);
            *result = HTCLIENT;
            if (!IsZoomed(hwnd) && !m_window->isFullScreen() && native.y < resizeBorder(hwnd) / 2) {
                *result = HTTOP;
                return true;
            }
            const QPoint pos = QPointF(native.x / m_window->devicePixelRatioF(), native.y / m_window->devicePixelRatioF()).toPoint();
            const QWidget* child = m_window->childAt(pos);
            if (child == m_maximizeButton) {
                // makes Windows show the snap layouts
                *result = HTMAXBUTTON;
            } else if (child != nullptr && child->property(s_dragAreaProperty).toBool()) {
                *result = HTCAPTION;
            }
            return true;
        }
        case WM_NCMOUSEMOVE: {
            const bool hover = msg->wParam == HTMAXBUTTON;
            m_maximizeButton->setFrameHover(hover);
            if (hover) {
                TRACKMOUSEEVENT track{ sizeof(TRACKMOUSEEVENT), TME_LEAVE | TME_NONCLIENT, hwnd, 0 };
                TrackMouseEvent(&track);
            }
            return false;
        }
        case WM_NCMOUSELEAVE:
        case WM_MOUSEMOVE:
            m_maximizeButton->setFrameHover(false);
            return false;
        case WM_NCLBUTTONDOWN:
        case WM_NCLBUTTONDBLCLK:
            if (msg->wParam != HTMAXBUTTON) {
                return false;
            }
            m_maximizeButton->setFramePressed(true);
            *result = 0;
            return true;
        case WM_NCLBUTTONUP:
            if (msg->wParam != HTMAXBUTTON) {
                return false;
            }
            m_maximizeButton->setFramePressed(false);
            ShowWindow(hwnd, IsZoomed(hwnd) ? SW_RESTORE : SW_MAXIMIZE);
            *result = 0;
            return true;
        default:
            return false;
    }
}
#else
void WindowFrame::attach() {}

bool WindowFrame::nativeEvent([[maybe_unused]] void* message, [[maybe_unused]] qintptr* result)
{
    return false;
}
#endif
