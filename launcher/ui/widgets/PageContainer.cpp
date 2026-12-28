// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (C) 2022 Sefa Eyeoglu <contact@scrumplex.net>
 *  Copyright (c) 2022 Jamie Mansfield <jmansfield@cadixdev.org>
 *  Copyright (C) 2023 TheKodeToad <TheKodeToad@proton.me>
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <https://www.gnu.org/licenses/>.
 *
 * This file incorporates work covered by the following copyright and
 * permission notice:
 *
 *      Copyright 2013-2021 MultiMC Contributors
 *
 *      Licensed under the Apache License, Version 2.0 (the "License");
 *      you may not use this file except in compliance with the License.
 *      You may obtain a copy of the License at
 *
 *          http://www.apache.org/licenses/LICENSE-2.0
 *
 *      Unless required by applicable law or agreed to in writing, software
 *      distributed under the License is distributed on an "AS IS" BASIS,
 *      WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *      See the License for the specific language governing permissions and
 *      limitations under the License.
 */

#include "PageContainer.h"
#include "BuildConfig.h"
#include "PageContainer_p.h"

#include <QDialogButtonBox>
#include <QFontInfo>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QMainWindow>
#include <QPushButton>
#include <QSortFilterProxyModel>
#include <QStackedLayout>
#include <QStyledItemDelegate>
#include <QToolBar>
#include <QUrl>
#include <utility>

#include "settings/SettingsObject.h"

#include "ui/modern/ModernStyle.h"
#include "ui/modern/Panel.h"
#include "ui/modern/WindowFrame.h"
#include "ui/widgets/IconLabel.h"

#include "Application.h"
#include "DesktopServices.h"

class PageEntryFilterModel : public QSortFilterProxyModel {
   public:
    explicit PageEntryFilterModel(QObject* parent = nullptr) : QSortFilterProxyModel(parent) {}

   protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex& sourceParent) const override
    {
        const QString pattern = filterRegularExpression().pattern();
        auto* const model = static_cast<PageModel*>(sourceModel());
        auto* const page = model->pages().at(sourceRow);
        if (!page->shouldDisplay()) {
            return false;
        }
        // Regular contents check, then check page-filter.
        return QSortFilterProxyModel::filterAcceptsRow(sourceRow, sourceParent);
    }
};

PageContainer::PageContainer(BasePageProvider* pageProvider, QString defaultId, QWidget* parent)
    : QWidget(parent), m_proxyModel(new PageEntryFilterModel(this)), m_model(new PageModel(this))
{
    createUI();
    useSidebarStyle(true);

    int counter = 0;
    auto pages = pageProvider->getPages();
    for (auto* page : pages) {
        auto* widget = dynamic_cast<QWidget*>(page);
        widget->setParent(this);
        page->stackIndex = m_pageStack->addWidget(widget);
        page->listIndex = counter;
        page->setParentContainer(this);
        counter++;
    }
    m_model->setPages(pages);

    m_proxyModel->setSourceModel(m_model);
    m_proxyModel->setFilterCaseSensitivity(Qt::CaseInsensitive);

    if (ModernStyle::isActive()) {
        m_pageList->setIconSize(QSize(modernPageIconSize, modernPageIconSize));
    } else {
        m_pageList->setIconSize(QSize(pageIconSize, pageIconSize));
    }
    m_pageList->setSelectionMode(QAbstractItemView::SingleSelection);
    m_pageList->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_pageList->setSizeAdjustPolicy(QAbstractScrollArea::AdjustToContents);
    m_pageList->setModel(m_proxyModel);
    connect(m_pageList->selectionModel(), &QItemSelectionModel::currentRowChanged, this, &PageContainer::currentChanged);
    m_pageStack->setStackingMode(QStackedLayout::StackOne);
    m_pageList->setFocus();
    selectPage(std::move(defaultId));
}

bool PageContainer::selectPage(QString pageId)
{
    // now find what we want to have selected...
    auto* page = m_model->findPageEntryById(pageId);
    QModelIndex index;
    if (page) {
        index = m_proxyModel->mapFromSource(m_model->index(page->listIndex));
    }
    if (!index.isValid()) {
        index = m_proxyModel->index(0, 0);
    }
    if (index.isValid()) {
        m_pageList->setCurrentIndex(index);
        return true;
    }
    return false;
}

BasePage* PageContainer::getPage(QString pageId)
{
    return m_model->findPageEntryById(pageId);
}

BasePage* PageContainer::selectedPage() const
{
    return m_currentPage;
}

const QList<BasePage*>& PageContainer::getPages() const
{
    return m_model->pages();
}

void PageContainer::refreshContainer()
{
    m_proxyModel->invalidate();
    if (!m_currentPage->shouldDisplay()) {
        auto index = m_proxyModel->index(0, 0);
        if (index.isValid()) {
            m_pageList->setCurrentIndex(index);
        } else {
            // FIXME: unhandled corner case: what to do when there's no page to select?
        }
    }
}

void PageContainer::createUI()
{
    m_pageStack = new QStackedLayout;
    m_pageList = new PageView;
    m_pageList->setObjectName(QStringLiteral("pageList"));
    m_header = new QLabel();

    QFont headerLabelFont = m_header->font();
    headerLabelFont.setBold(true);
    const int pointSize = headerLabelFont.pointSize();
    if (pointSize > 0) {
        headerLabelFont.setPointSize(pointSize + 2);
    }
    m_header->setFont(headerLabelFont);

    m_headerLayout = new QHBoxLayout;
    m_headerLayout->addWidget(m_header);
    m_headerLayout->setContentsMargins(0, 6, 0, 0);

    m_pageStack->setContentsMargins(0, 0, 0, 0);
    m_pageStack->addWidget(new QWidget(this));

    // QStackedLayout ignores its margins
    m_stackLayout = new QHBoxLayout;
    m_stackLayout->setContentsMargins(0, 0, 0, 0);
    m_stackLayout->addLayout(m_pageStack);

    m_buttonLayout = new QHBoxLayout;
    m_buttonLayout->setContentsMargins(0, 0, 0, 0);

    m_layout = new QGridLayout;
    m_layout->addLayout(m_headerLayout, 0, 1, 1, 1);
    m_layout->addWidget(m_pageList, 0, 0, 3, 1);
    m_layout->addLayout(m_stackLayout, 1, 1, 1, 1);
    m_layout->addLayout(m_buttonLayout, 2, 1, 1, 1);
    m_layout->setRowStretch(1, 1);
    m_layout->setColumnStretch(1, 4);
    m_layout->setContentsMargins(0, 0, 0, 0);
    setLayout(m_layout);
}

void PageContainer::retranslate()
{
    updateHeader();

    for (auto* page : m_model->pages()) {
        page->retranslate();
    }
}

void PageContainer::addButtons(QWidget* buttons)
{
    m_buttonLayout->addWidget(buttons);
}

void PageContainer::addButtons(QLayout* buttons)
{
    m_buttonLayout->addLayout(buttons);
}

void PageContainer::useSidebarStyle(bool sidebar)
{
    m_pageList->setProperty("_kde_side_panel_view", sidebar);
}

void PageContainer::useWindowFrame(QSize minimumSize)
{
    if (!ModernStyle::isActive() || m_frame != nullptr) {
        return;
    }
    m_frame = new WindowFrame(window());
    window()->setMinimumSize(minimumSize);

    m_contentPanel = new Panel(this);
    m_contentPanel->lower();
    WindowFrame::setDragArea(m_contentPanel);
    m_layout->addWidget(m_contentPanel, 0, 1, 3, 1);

    m_sidePanel = new Panel(this);
    m_sidePanel->setFixedWidth(ModernStyle::PageListWidth);
    m_sidePanel->setVisible(!m_pageListHidden);
    WindowFrame::setDragArea(m_sidePanel);
    m_layout->removeWidget(m_pageList);
    m_layout->addWidget(m_sidePanel, 0, 0, 3, 1);

    auto* title = new QLabel(window()->windowTitle(), m_sidePanel);
    title->setObjectName(QStringLiteral("windowTitle"));
    title->setTextFormat(Qt::PlainText);
    title->setWordWrap(true);
    title->setMinimumHeight(ModernStyle::HeaderHeight);
    title->setContentsMargins(10, 8, 10, 8);
    // let the frame handle the mouse
    title->setAttribute(Qt::WA_TransparentForMouseEvents);
    connect(window(), &QWidget::windowTitleChanged, title, &QLabel::setText);
    connect(window(), &QWidget::windowTitleChanged, this, &PageContainer::updateHeader);

    auto* sideLayout = new QVBoxLayout(m_sidePanel);
    sideLayout->setContentsMargins(12, 0, 12, 12);
    sideLayout->setSpacing(4);
    sideLayout->addWidget(title);
    sideLayout->addWidget(m_pageList, 1);

    // the style sheet sets its font
    m_header->setObjectName(QStringLiteral("pageTitle"));
    m_header->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_header->setMinimumHeight(ModernStyle::HeaderHeight);
    m_header->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    m_headerLayout->setContentsMargins(22, 0, 12, 0);
    m_headerLayout->setSpacing(12);
    if (m_frame->captionButtons() != nullptr) {
        m_headerLayout->addWidget(m_frame->captionButtons());
    }
    m_stackLayout->setContentsMargins(20, 0, 20, 0);
    m_buttonLayout->setContentsMargins(20, 14, 20, 18);
    m_layout->setSpacing(0);
    // inherited by the layout of the buttons
    m_buttonLayout->setSpacing(8);
    for (int i = 0; i < m_buttonLayout->count(); i++) {
        auto* item = m_buttonLayout->itemAt(i);
        if (item->widget() != nullptr) {
            item->widget()->setContentsMargins(0, 0, 0, 0);
        } else if (item->layout() != nullptr) {
            item->layout()->setContentsMargins(0, 0, 0, 0);
        }
    }

    // the spacing around the pages is the same for all of them
    for (auto* page : m_model->pages()) {
        auto* widget = dynamic_cast<QWidget*>(page);
        if (auto* mainWindow = qobject_cast<QMainWindow*>(widget)) {
            // keep the content away from the tool bar at its right
            if (mainWindow->centralWidget() != nullptr && mainWindow->centralWidget()->layout() != nullptr) {
                const auto* toolBar = mainWindow->findChild<QToolBar*>(QString(), Qt::FindDirectChildrenOnly);
                const bool hasToolBar = toolBar != nullptr && !toolBar->isHidden();
                mainWindow->centralWidget()->layout()->setContentsMargins(0, 0, hasToolBar ? 12 : 0, 0);
            }
        } else if (widget->layout() != nullptr) {
            widget->layout()->setContentsMargins(0, 0, 0, 0);
        }
    }

    updateFrameColors();
    updateHeader();
    m_frame->attach();
}

void PageContainer::updateFrameColors()
{
    if (m_frame == nullptr) {
        return;
    }
    if (ModernStyle::isActive()) {
        m_sidePanel->setColor(m_frame->isCustom() ? ModernStyle::black(ModernStyle::ShadeSide) : ModernStyle::SolidSide);
        // only the page list is translucent
        m_contentPanel->setColor(ModernStyle::SolidMain);
        m_frame->setCaptionColor(ModernStyle::white(0.92));
    } else {
        // the theme was changed while the window is open
        m_sidePanel->setColor(palette().color(QPalette::Window));
        m_contentPanel->setColor(palette().color(QPalette::Window));
        m_frame->setCaptionColor(palette().color(QPalette::WindowText));
    }
}

void PageContainer::hidePageList()
{
    m_pageListHidden = true;
    m_pageList->hide();
    if (m_sidePanel != nullptr) {
        m_sidePanel->hide();
    }
    updateHeader();
}

void PageContainer::updateHeader()
{
    QString title = m_currentPage != nullptr ? m_currentPage->displayName() : QString();
    if (m_frame != nullptr && m_pageListHidden) {
        // the title is usually above the page list
        title = window()->windowTitle();
    }
    const QString summary = m_currentPage != nullptr ? m_currentPage->summary() : QString();
    if (summary.isEmpty()) {
        m_header->setTextFormat(Qt::PlainText);
        m_header->setText(title);
        return;
    }
    QColor color = palette().color(QPalette::WindowText);
    color.setAlphaF(0.6F);
    m_header->setTextFormat(Qt::RichText);
    m_header->setText(
        QStringLiteral("%1&nbsp;&nbsp; <span style='font-size: %2pt; font-weight: 400; color: rgba(%3, %4, %5, %6)'>%7</span>")
            .arg(title.toHtmlEscaped())
            .arg(QFontInfo(font()).pointSizeF())
            .arg(color.red())
            .arg(color.green())
            .arg(color.blue())
            .arg(color.alphaF())
            .arg(summary.toHtmlEscaped()));
}

void PageContainer::showPage(int row)
{
    if (m_currentPage) {
        m_currentPage->closed();
        if (m_saveOnPageChange) {
            m_currentPage->apply();
        }
    }
    if (row != -1) {
        m_currentPage = m_model->pages().at(row);
    } else {
        m_currentPage = nullptr;
    }
    if (m_currentPage) {
        m_pageStack->setCurrentIndex(m_currentPage->stackIndex);
        updateHeader();
        m_currentPage->opened();
    } else {
        m_pageStack->setCurrentIndex(0);
        updateHeader();
    }
}

void PageContainer::help()
{
    if (m_currentPage) {
        QString pageId = m_currentPage->helpPage();
        if (pageId.isEmpty()) {
            return;
        }
        DesktopServices::openUrl(QUrl(BuildConfig.HELP_URL.arg(pageId)));
    }
}

void PageContainer::currentChanged(const QModelIndex& current)
{
    int selectedIndex = current.isValid() ? m_proxyModel->mapToSource(current).row() : -1;

    Q_ASSERT(selectedIndex < m_model->pages().size() && selectedIndex >= 0);

    auto* selected = m_model->pages().at(selectedIndex);
    auto* previous = m_currentPage;

    emit selectedPageChanged(previous, selected);

    showPage(selectedIndex);
}

bool PageContainer::prepareToClose()
{
    if (!m_saveOnPageChange && !saveAll()) {
        return false;
    }
    if (m_currentPage) {
        if (m_saveOnPageChange) {
            // NOTE: we only need to save the current page if we're saving on page change
            m_currentPage->apply();
        }
        m_currentPage->closed();
    }
    return true;
}

bool PageContainer::saveAll()
{
    for (auto* page : m_model->pages()) {
        if (!page->apply()) {
            return false;
        }
    }
    return true;
}

void PageContainer::changeEvent(QEvent* event)
{
    if (event->type() == QEvent::LanguageChange) {
        retranslate();
    } else if (event->type() == QEvent::StyleChange || event->type() == QEvent::PaletteChange) {
        updateFrameColors();
    }
    QWidget::changeEvent(event);
}
