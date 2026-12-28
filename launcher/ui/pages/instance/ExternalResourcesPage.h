#pragma once

#include <QMainWindow>
#include <QSortFilterProxyModel>
#include <QTimer>

#include "Application.h"
#include "minecraft/MinecraftInstance.h"
#include "ui/modern/CardDelegate.h"
#include "ui/modern/DetailsPanel.h"
#include "ui/pages/BasePage.h"

class FlowLayout;
class GlyphButton;
class Resource;
class ResourceFolderModel;

namespace Ui {
class ExternalResourcesPage;
}

/* This page is used as a base for pages in which the user can manage external resources
 * related to the game, such as mods, shaders or resource packs. */
class ExternalResourcesPage : public QMainWindow, public BasePage {
    Q_OBJECT

   public:
    explicit ExternalResourcesPage(MinecraftInstance* instance, ResourceFolderModel* model, QWidget* parent = nullptr);
    ~ExternalResourcesPage() override;

    QString displayName() const override = 0;
    QIcon icon() const override = 0;
    QString id() const override = 0;
    QString helpPage() const override = 0;

    QString summary() const override { return m_summary; }

    bool shouldDisplay() const override = 0;

    void openedImpl() override;
    void closedImpl() override;

    void retranslate() override;

   protected:
    bool eventFilter(QObject* obj, QEvent* ev) override;
    bool listFilter(QKeyEvent* keyEvent);
    QMenu* createPopupMenu() override;

   public slots:
    virtual void updateActions();

   protected slots:
    void itemActivated(const QModelIndex& index);
    void filterTextChanged(const QString& newContents);

    virtual void addItem();
    void removeItem();
    virtual void removeItems(const QItemSelection& selection);

    virtual void enableItem();
    virtual void disableItem();

    virtual void viewHomepage();

    virtual void viewFolder();
    virtual void viewConfigs();

    void showContextMenu(const QPoint& pos);

    void lockUpdates();
    void unlockUpdates();

   protected:
    /// What the list shows of it
    virtual CardDelegate::Card card(Resource& resource) const;
    /// What is shown of it beside the list
    virtual DetailsPanel::Details details(Resource& resource) const;

    /// Adds a button to the row above the list, at the end of it or before another one
    GlyphButton* addAction(const QString& glyph, QAction* action, const QString& text = {}, QWidget* before = nullptr);
    void insertInActions(QWidget* widget, QWidget* before);

    static QIcon picture(Resource& resource);
    static QIcon sourceIcon(const Resource& resource);

   private:
    void createList();
    void createActions();
    void createPanel();
    void updateCounts();
    void updatePanel();
    Resource& resourceAt(const QModelIndex& index) const;

   protected:
    MinecraftInstance* m_instance = nullptr;

    Ui::ExternalResourcesPage* m_ui = nullptr;
    ResourceFolderModel* m_model;
    QSortFilterProxyModel* m_filterModel = nullptr;

    QString m_fileSelectionFilter;
    QString m_viewFilter;

    GlyphButton* m_resetButton = nullptr;
    GlyphButton* m_folderButton = nullptr;

   private:
    QString m_summary;
    FlowLayout* m_actionsLayout = nullptr;
    DetailsPanel* m_panel = nullptr;
    GlyphButton* m_lockButton = nullptr;
    GlyphButton* m_commonLockButton = nullptr;
    QTimer m_panelTimer;
};
