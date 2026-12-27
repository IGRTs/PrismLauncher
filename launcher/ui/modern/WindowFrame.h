// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#pragma once

#include <QAbstractNativeEventFilter>
#include <QByteArray>
#include <QColor>
#include <QObject>
#include <QtTypes>

class ModernButton;
class QWidget;

/**
 * Lets the content of a window extend into its title bar.
 *
 * On Windows 11 the title bar is removed (keeping the native shadow, resize borders and snap layouts) and a blurred backdrop is shown
 * behind translucent widgets. Elsewhere the system frame is kept, and captionButtons() returns nullptr.
 *
 * Dialogs only get a close button. Must be created before the window is shown.
 */
class WindowFrame : public QObject, public QAbstractNativeEventFilter {
    Q_OBJECT
   public:
    /// Without a backdrop, the window is painted as usual
    explicit WindowFrame(QWidget* window, bool backdrop = true);
    ~WindowFrame() override;

    bool isCustom() const { return m_custom; }
    /// Minimize, maximize and close; add it to a layout of the window
    QWidget* captionButtons() const { return m_captionButtons; }

    /**
     * Adds a title bar, with the title and the buttons, above the contents of a dialog.
     * Does nothing if the window already has a frame, or if it does not have a layout. Call before restoring its geometry.
     */
    static void addTitleBar(QWidget* window);

    /// The empty area of this widget moves the window
    static void setDragArea(QWidget* widget);

    void setCaptionColor(const QColor& color);

    /// Creates the native window. Call before restoring the geometry.
    void attach();

    bool eventFilter(QObject* watched, QEvent* event) override;
    bool nativeEventFilter(const QByteArray& eventType, void* message, qintptr* result) override;

   private:
    void updateMaximizeGlyph();

    QWidget* m_window;
    QWidget* m_captionButtons = nullptr;
    ModernButton* m_maximizeButton = nullptr;
    quintptr m_handle = 0;
    bool m_backdrop;
    bool m_custom = false;
};
