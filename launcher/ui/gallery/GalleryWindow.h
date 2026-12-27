// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#pragma once

#include <QModelIndexList>
#include <QWidget>

class GalleryFilter;
class GalleryModel;
class Panel;
class QComboBox;
class QDateEdit;
class QLabel;
class QListView;
class QListWidget;
class WindowFrame;

/// Window with the screenshots of all of the instances, which can be filtered by instance and date.
class GalleryWindow : public QWidget {
    Q_OBJECT
   public:
    explicit GalleryWindow(QWidget* parent = nullptr);

   protected:
    void changeEvent(QEvent* event) override;
    void closeEvent(QCloseEvent* event) override;

   private:
    QWidget* createSidebar();
    QWidget* createHeader();
    void createGrid();

    void updateInstances();
    void updateDates();
    void updateLabels();

    QStringList selectedPaths() const;
    void showMenu(const QPoint& pos);
    void open(const QModelIndex& index);
    void copyImage();
    void copyFiles();
    void deleteSelected();

    GalleryModel* m_model;
    GalleryFilter* m_filter;
    WindowFrame* m_frame;
    Panel* m_sidebar = nullptr;
    Panel* m_contents = nullptr;
    QListWidget* m_instances = nullptr;
    QLabel* m_title = nullptr;
    QLabel* m_count = nullptr;
    QLabel* m_empty = nullptr;
    QComboBox* m_period = nullptr;
    QWidget* m_customPeriod = nullptr;
    QDateEdit* m_from = nullptr;
    QDateEdit* m_to = nullptr;
    QListView* m_grid = nullptr;
};
