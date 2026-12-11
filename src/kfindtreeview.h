/*
    kfindtreeview.h
    SPDX-FileCopyrightText: 2009 Dario Andres Rodriguez <andresbajotierra@gmail.com>

    SPDX-License-Identifier: GPL-2.0-or-later

*/

#ifndef KFINDTREEVIEW__H
#define KFINDTREEVIEW__H

#include <KFileItem>

#include <QAbstractTableModel>
#include <QDir>
#include <QDragMoveEvent>
#include <QIcon>
#include <QListView>
#include <QSet>
#include <QSortFilterProxyModel>
#include <QTreeView>
#include <QUrl>
#include <QWheelEvent>

class QMenu;
class KFindTreeView;
class KActionCollection;
class KfindDlg;

namespace KIO
{
class PreviewJob;
}

class KFindItem
{
public:
    explicit KFindItem(const KFileItem & = KFileItem(), const QString &subDir = QString(), const QString &matchingLine = QString());

    QVariant data(int column, int role) const;

    KFileItem getFileItem() const;

    bool isValid() const;

    void setIcon(const QIcon &icon);

private:
    KFileItem m_fileItem;
    QString m_matchingLine;
    QString m_subDir;
    QString m_permission;
    QIcon m_icon;
};

class KFindItemModel : public QAbstractTableModel
{
public:
    explicit KFindItemModel(KFindTreeView *parent);

    void insertFileItems(const QList< QPair<KFileItem, QString> > &);

    void removeItem(const QUrl &);
    bool isInserted(const QUrl &);

    void updateIcon(const QUrl &url, const QIcon &icon);
    void resetIcons();

    void clear();

    Qt::DropActions supportedDropActions() const override;

    Qt::ItemFlags flags(const QModelIndex &) const override;
    QMimeData *mimeData(const QModelIndexList &) const override;

    int columnCount(const QModelIndex &parent = QModelIndex()) const override;

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override;

    KFindItem itemAtIndex(const QModelIndex &index) const;

    QList<KFindItem> getItemList() const;

private:
    QList<KFindItem> m_itemList;
    KFindTreeView *m_view;
};

class KFindSortFilterProxyModel : public QSortFilterProxyModel
{
    Q_OBJECT

public:
    explicit KFindSortFilterProxyModel(QObject *parent = nullptr)
        : QSortFilterProxyModel(parent)
    {
    }

    /**
     * Hide a URL from the view for the rest of the current search only.
     * Never persisted; cleared automatically on the next beginSearch().
     */
    void hideUrl(const QUrl &url);
    void clearHidden();

protected:
    bool lessThan(const QModelIndex &left, const QModelIndex &right) const override;
    bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;

private:
    QSet<QUrl> m_hiddenUrls;
};

class KFindTreeView : public QTreeView
{
    Q_OBJECT
public:
    explicit KFindTreeView(QWidget *parent, KfindDlg *findDialog);
    ~KFindTreeView() override;

    void beginSearch(const QUrl &baseUrl);
    void endSearch();

    void insertItems(const QList< QPair<KFileItem, QString> > &);
    void removeItem(const QUrl &url);

    bool isInserted(const QUrl &url) const;

    QString reducedDir(const QString &fullDir);

    int itemCount() const;

    QList<QUrl> selectedUrls() const;
    KFileItemList selectedFileItems() const;

    /**
     * Open a single item, given a proxy-model index. Used by both this
     * view's own slotExecute() (single/double-click handling) and
     * KFindIconView's doubleClicked, so the two views open files the
     * same way without duplicating the KIO::OpenUrlJob setup.
     */
    void openItem(const QModelIndex &proxyIndex);

    /**
     * Build and show the right-click context menu for a given selection,
     * at an already-computed global screen position. Shared by this
     * view's own contextMenuRequested() and by KFindIconView, so both
     * views get the identical menu (Open/Copy/Delete/Ignore/Hide/etc.)
     * regardless of which one the user right-clicked in.
     */
    void showContextMenu(const KFileItemList &fileList, const QPoint &globalPos);

public Q_SLOTS:
    void copySelection();
    void copySelectionPath();
    void contextMenuRequested(const QPoint &p);
    void saveResults();
    void setThumbnailsEnabled(bool enabled);

    /**
     * Remove any currently displayed items that now match the persisted
     * ignore list, without re-running the search. Called after the ignore
     * list itself is edited (e.g. via the Ignore List dialog), since
     * adding/editing a pattern there doesn't otherwise touch results
     * already on screen.
     */
    void recheckIgnoreList();

private Q_SLOTS:
    void deleteSelectedFiles();
    void moveToTrashSelectedFiles();
    void selectedFileProperties();

    void slotExecute(const QModelIndex &index);
    void slotExecuteSelected();

    void openContainingFolder();

    void showIgnoreMenu(const KFileItem &item, const QPoint &globalPos);
    void addToIgnoreList(const QString &pattern);

    void showHideMenu(const KFileItem &item, const QPoint &globalPos);
    QStringList searchSubfolderHierarchy(const QStringList &hierarchy) const;
    void addToHideList(const QString &pattern);

    void slotGotPreview(const KFileItem &item, const QPixmap &preview);
    void startPreviewJob();

    void reconfigureMouseSettings();
    void updateMouseButtons();

protected:
    void dragMoveEvent(QDragMoveEvent *e) override;

Q_SIGNALS:
    void resultSelected(bool);

private:
    void resizeToContents();
    void requestPreviews(const KFileItemList &items);

    QList<QPersistentModelIndex> selectedVisibleIndexes();

    QDir m_baseDir;
    bool m_thumbnailsEnabled = true;
    // One PreviewJob at a time, because 30+ parallel jobs pushed thumbnails past KIO's 5 s limit
    KFileItemList m_pendingPreviews;
    bool m_previewRunning = false;
    QSet<QUrl> m_previewRetried; // KIO drops a thumbnail that takes over 5 s, so retry each once

    KFindItemModel *const m_model;
    KFindSortFilterProxyModel *const m_proxyModel;
    KActionCollection *m_actionCollection = nullptr;
    QMenu *m_contextMenu = nullptr;

    Qt::MouseButtons m_mouseButtons;

    KfindDlg *const m_kfindDialog;
};

/**
 * Grid/icon display for search results, mirroring Dolphin's Icons view.
 * Shares KFindTreeView's model and selection model directly (no
 * duplicated selection state), and delegates opening files and building
 * the right-click menu back to that view, so both views behave
 * identically and stay in sync no matter which one the user last
 * interacted with.
 */
class KFindIconView : public QListView
{
    Q_OBJECT
public:
    explicit KFindIconView(QWidget *parent, KFindTreeView *treeView);

protected:
    /**
     * Ctrl+scroll zooms icon size in/out, like Dolphin. Plain scroll
     * (no Ctrl) is passed through unchanged for normal scrolling.
     */
    void wheelEvent(QWheelEvent *event) override;

private:
    KFindTreeView *const m_treeView;
};

#endif
