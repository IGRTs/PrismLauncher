// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#pragma once

#include <QByteArray>
#include <QObject>
#include <QtTypes>

class ModernButton;
class QWidget;

/**
 * Lets the content of a window extend into its title bar.
 *
 * On Windows 11 the title bar is removed (keeping the native shadow, resize borders and snap layouts) and Mica is shown behind translucent
 * widgets. Elsewhere the system frame is kept, and captionButtons() returns nullptr.
 *
 * Must be created before the window is shown.
 */
class WindowFrame : public QObject {
    Q_OBJECT
   public:
    explicit WindowFrame(QWidget* window);

    bool isCustom() const { return m_custom; }
    /// Minimize, maximize and close
    QWidget* captionButtons() const { return m_captionButtons; }

    /// The empty area of this widget moves the window
    static void setDragArea(QWidget* widget);

    /// Call after the native window was created
    void attach();
    /// Call from QWidget::nativeEvent
    bool nativeEvent(void* message, qintptr* result);

    bool eventFilter(QObject* watched, QEvent* event) override;

   private:
    void updateMaximizeGlyph();

    QWidget* m_window;
    QWidget* m_captionButtons = nullptr;
    ModernButton* m_maximizeButton = nullptr;
    bool m_custom = false;
};
