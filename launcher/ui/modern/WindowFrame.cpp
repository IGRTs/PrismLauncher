// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#include "WindowFrame.h"

#include <QCoreApplication>
#include <QDialog>
#include <QEvent>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QMainWindow>
#include <QOperatingSystemVersion>
#include <QWidget>
#include <QWindow>
#include <QWizard>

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
constexpr int s_titleBarHeight = 46;
constexpr QMargins s_dialogMargins(18, 4, 18, 18);

#ifdef Q_OS_WIN
int resizeBorder(HWND hwnd)
{
    const UINT dpi = GetDpiForWindow(hwnd);
    return GetSystemMetricsForDpi(SM_CYSIZEFRAME, dpi) + GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
}
#endif
}  // namespace

WindowFrame::WindowFrame(QWidget* window, bool backdrop) : QObject(window), m_window(window), m_backdrop(backdrop)
{
#ifdef Q_OS_WIN
    // DWMWA_SYSTEMBACKDROP_TYPE is available since 22H2
    m_custom = QOperatingSystemVersion::current() >= QOperatingSystemVersion(QOperatingSystemVersion::Windows, 10, 0, 22621);
#endif
    if (!m_custom) {
        return;
    }

    if (backdrop) {
        window->setAttribute(Qt::WA_TranslucentBackground);
    }
    window->installEventFilter(this);

    m_captionButtons = new QWidget(window);
    m_captionButtons->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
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

    if (qobject_cast<QDialog*>(window) == nullptr) {
        auto* minimize = addButton("minimize", tr("Minimize"));
        connect(minimize, &QToolButton::clicked, window, &QWidget::showMinimized);
        // its mouse events are handled in nativeEventFilter
        m_maximizeButton = addButton("maximize", tr("Maximize"));
    }
    auto* close = addButton("close", tr("Close"));
    close->setHoverColor(QColor(196, 43, 28));
    connect(close, &QToolButton::clicked, window, &QWidget::close);

    QCoreApplication::instance()->installNativeEventFilter(this);
}

WindowFrame::~WindowFrame()
{
    if (m_custom && QCoreApplication::instance() != nullptr) {
        QCoreApplication::instance()->removeNativeEventFilter(this);
    }
}

void WindowFrame::addTitleBar(QWidget* window)
{
    auto* mainWindow = qobject_cast<QMainWindow*>(window);
    QLayout* contents = window->layout();
    if (qobject_cast<QWizard*>(window) != nullptr) {
        // the layout of the wizards belongs to a widget that covers the whole window
        for (auto* child : window->findChildren<QWidget*>(Qt::FindDirectChildrenOnly)) {
            if (qobject_cast<QGridLayout*>(child->layout()) != nullptr) {
                contents = child->layout();
            }
        }
    }
    if (contents == nullptr || window->findChild<WindowFrame*>(Qt::FindDirectChildrenOnly) != nullptr) {
        return;
    }
    auto* frame = new WindowFrame(window, false);
    if (!frame->isCustom()) {
        return;
    }

    auto* titleBar = new QWidget(window);
    titleBar->setFixedHeight(s_titleBarHeight);
    setDragArea(titleBar);
    auto* layout = new QHBoxLayout(titleBar);
    layout->setContentsMargins(18, 0, 12, 0);
    layout->setSpacing(12);
    auto* title = new QLabel(titleBar);
    title->setObjectName(QStringLiteral("windowTitle"));
    title->setTextFormat(Qt::PlainText);
    // a long title must not make the window wider
    title->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    title->setAttribute(Qt::WA_TransparentForMouseEvents);
    const auto setTitle = [title](const QString& text) {
        title->setText(text.isEmpty() ? QGuiApplication::applicationDisplayName() : text);
    };
    setTitle(window->windowTitle());
    connect(window, &QWidget::windowTitleChanged, title, setTitle);
    layout->addWidget(title, 1);
    layout->addWidget(frame->captionButtons());

    QSize size = window->size();
    if (mainWindow != nullptr) {
        mainWindow->setMenuWidget(titleBar);
    } else {
        // any layout can have a menu bar, which is above its contents and ignores its margins
        contents->setMenuBar(titleBar);
        // without margins, the contents take care of the spacing
        const QMargins margins = contents->contentsMargins();
        if (margins.left() > 0) {
            contents->setContentsMargins(s_dialogMargins);
            size += QSize(s_dialogMargins.left() + s_dialogMargins.right() - margins.left() - margins.right(),
                          s_dialogMargins.top() + s_dialogMargins.bottom() - margins.top() - margins.bottom());
        }
    }
    titleBar->show();
    frame->attach();
    // attaching changes the size, because the window had a native title bar until then
    window->resize(size + QSize(0, s_titleBarHeight));
}

void WindowFrame::setDragArea(QWidget* widget)
{
    widget->setProperty(s_dragAreaProperty, true);
}

void WindowFrame::setCaptionColor(const QColor& color)
{
    if (m_captionButtons == nullptr) {
        return;
    }
    for (auto* button : m_captionButtons->findChildren<ModernButton*>()) {
        button->setGlyphColor(color);
    }
}

void WindowFrame::updateMaximizeGlyph()
{
    if (m_maximizeButton == nullptr) {
        return;
    }
    m_maximizeButton->setGlyph(m_window->isMaximized() ? "restore" : "maximize");
}

bool WindowFrame::eventFilter(QObject* watched, QEvent* event)
{
    switch (event->type()) {
        case QEvent::WindowStateChange:
            updateMaximizeGlyph();
            break;
        case QEvent::WinIdChange:
            // changing the window flags creates a new native window
            if (m_handle != 0 && m_window->internalWinId() != 0 && m_window->internalWinId() != m_handle) {
                attach();
            }
            break;
        default:
            break;
    }
    return QObject::eventFilter(watched, event);
}

#ifdef Q_OS_WIN
void WindowFrame::attach()
{
    if (!m_custom) {
        return;
    }
    // Asking for the id also makes every widget of the parent of a dialog native. They would cover the parent and receive the
    // mouse events in its place, so that it could no longer be moved.
    const bool noNativeSiblings = QCoreApplication::testAttribute(Qt::AA_DontCreateNativeWidgetSiblings);
    QCoreApplication::setAttribute(Qt::AA_DontCreateNativeWidgetSiblings);
    auto* hwnd = reinterpret_cast<HWND>(m_window->winId());
    QCoreApplication::setAttribute(Qt::AA_DontCreateNativeWidgetSiblings, noNativeSiblings);
    m_handle = reinterpret_cast<quintptr>(hwnd);

    const BOOL dark = TRUE;
    DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
    // the backdrop is only drawn where the frame is
    const MARGINS margins{ -1, -1, -1, -1 };
    DwmExtendFrameIntoClientArea(hwnd, &margins);
    // acrylic: unlike Mica, it shows what is behind the window
    const DWM_SYSTEMBACKDROP_TYPE backdrop = m_backdrop ? DWMSBT_TRANSIENTWINDOW : DWMSBT_NONE;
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

bool WindowFrame::nativeEventFilter([[maybe_unused]] const QByteArray& eventType, void* message, qintptr* result)
{
    // there is no result for the messages that come from the queue, such as the ones of the mouse
    qintptr ignored = 0;
    if (result == nullptr) {
        result = &ignored;
    }
    const auto* msg = static_cast<MSG*>(message);
    HWND hwnd = msg->hwnd;
    if (m_handle == 0 || reinterpret_cast<quintptr>(hwnd) != m_handle) {
        return false;
    }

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
            if (child != nullptr && child == m_maximizeButton) {
                // makes Windows show the snap layouts
                *result = HTMAXBUTTON;
            } else if (child != nullptr && child->property(s_dragAreaProperty).toBool()) {
                *result = HTCAPTION;
            }
            return true;
        }
        case WM_NCACTIVATE:
            // the backdrop turns into a solid color in windows that are drawn as inactive
            *result = DefWindowProcW(hwnd, msg->message, TRUE, msg->lParam);
            return true;
        case WM_NCMOUSEMOVE: {
            if (m_maximizeButton == nullptr) {
                return false;
            }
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
            if (m_maximizeButton != nullptr) {
                m_maximizeButton->setFrameHover(false);
            }
            return false;
        case WM_NCLBUTTONDOWN:
        case WM_NCLBUTTONDBLCLK:
            if (m_maximizeButton == nullptr || msg->wParam != HTMAXBUTTON) {
                return false;
            }
            m_maximizeButton->setFramePressed(true);
            *result = 0;
            return true;
        case WM_NCLBUTTONUP:
            if (m_maximizeButton == nullptr || msg->wParam != HTMAXBUTTON) {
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

bool WindowFrame::nativeEventFilter([[maybe_unused]] const QByteArray& eventType,
                                    [[maybe_unused]] void* message,
                                    [[maybe_unused]] qintptr* result)
{
    return false;
}
#endif
