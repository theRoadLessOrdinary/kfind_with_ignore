/*
    kfinddlg.cpp

    SPDX-License-Identifier: GPL-2.0-or-later

*/

#include "kfinddlg.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QPushButton>
#include <QStackedWidget>
#include <QStatusBar>
#include <QDialog>
#include <QVBoxLayout>
#include <QListWidget>
#include <QLineEdit>
#include <QInputDialog>
#include <QLabel>

#include <KAboutApplicationDialog>
#include <KAboutData>
#include <KConfigGroup>
#include <KGuiItem>
#include <KHelpMenu>
#include <KLocalizedString>
#include <KMessageBox>
#include <KSharedConfig>

#include "kftabdlg.h"
#include "kquery.h"
#include "kfindtreeview.h"
#include "ignorelist.h"

KfindDlg::KfindDlg(const QUrl &url, QWidget *parent)
    : QDialog(parent)
{
    QHBoxLayout *mainLayout = new QHBoxLayout(this);
    setModal(true);
    QWidget::setWindowTitle(i18nc("@title:window", "Find Files/Folders"));

    QFrame *frame = new QFrame;
    mainLayout->addWidget(frame);

    // create tabwidget
    tabWidget = new KfindTabWidget(frame);
    mainLayout->addWidget(tabWidget);
    tabWidget->setURL(url);

    // prepare window for find results
    win = new KFindTreeView(frame, this);
    m_iconView = new KFindIconView(frame, win);

    m_resultsStack = new QStackedWidget(frame);
    m_resultsStack->addWidget(win);
    m_resultsStack->addWidget(m_iconView);

    mStatusBar = new QStatusBar(frame);
    
    m_labelStatus = new QLabel(mStatusBar);
    m_labelStatus->setAlignment (Qt::AlignLeft | Qt::AlignVCenter);
    m_labelStatus->setText(i18nc("the application is currently idle, there is no active search", "Idle."));

    m_labelProgress = new QLabel(mStatusBar);
    m_labelProgress->setAlignment (Qt::AlignRight | Qt::AlignVCenter);
    m_labelProgress->setText(QString());
    
    mStatusBar->addWidget(m_labelStatus, 1);
    mStatusBar->addWidget(m_labelProgress, 0);
    
    m_showThumbnailsCb = new QCheckBox(i18nc("@option:check", "Show t&humbnails"), frame);
    m_showThumbnailsCb->setChecked(true);

    m_iconsModeCb = new QCheckBox(i18nc("@option:check", "&Icons mode"), frame);

    QHBoxLayout *displayOptionsLayout = new QHBoxLayout();
    displayOptionsLayout->addWidget(m_showThumbnailsCb);
    displayOptionsLayout->addSpacing(16);
    displayOptionsLayout->addWidget(m_iconsModeCb);
    displayOptionsLayout->addStretch();

    QVBoxLayout *vBox = new QVBoxLayout(frame);
    vBox->addWidget(tabWidget, 0);
    vBox->addLayout(displayOptionsLayout, 0);
    vBox->addWidget(m_resultsStack, 1);
    vBox->addWidget(mStatusBar, 0);

    QDialogButtonBox *buttonBox = new QDialogButtonBox(QDialogButtonBox::Help | QDialogButtonBox::Close, this);
    m_findButton = new QPushButton;
    buttonBox->addButton(m_findButton, QDialogButtonBox::ActionRole);
    m_stopButton = new QPushButton;
    buttonBox->addButton(m_stopButton, QDialogButtonBox::ActionRole);
    m_saveAsButton = new QPushButton;
    buttonBox->addButton(m_saveAsButton, QDialogButtonBox::ActionRole);
    m_ignoreListButton = new QPushButton;
    buttonBox->addButton(m_ignoreListButton, QDialogButtonBox::ActionRole);
    m_settingsButton = new QPushButton;
    buttonBox->addButton(m_settingsButton, QDialogButtonBox::ActionRole);
    buttonBox->setOrientation(Qt::Vertical);
    m_findButton->setDefault(true);

    KGuiItem::assign(m_findButton, KStandardGuiItem::find());
    KGuiItem::assign(m_stopButton, KStandardGuiItem::stop());
    KGuiItem::assign(m_saveAsButton, KStandardGuiItem::saveAs());
    m_ignoreListButton->setText(i18nc("@action:button", "Ignore List..."));
    m_ignoreListButton->setIcon(QIcon::fromTheme(QStringLiteral("dialog-cancel")));
    m_settingsButton->setText(i18nc("@action:button", "Settings..."));
    m_settingsButton->setIcon(QIcon::fromTheme(QStringLiteral("configure")));

    m_findButton->setEnabled(true); // Enable "Find"
    m_stopButton->setEnabled(false); // Disable "Stop"
    m_saveAsButton->setEnabled(false); // Disable "Save As..."
    m_ignoreListButton->setEnabled(true); // Enable "Ignore List..."
    m_settingsButton->setEnabled(true); // Enable "Settings..."

    mainLayout->addWidget(buttonBox);

    connect(tabWidget, &KfindTabWidget::startSearch, this, &KfindDlg::startSearch);
    connect(m_findButton, &QPushButton::clicked, this, &KfindDlg::startSearch);
    connect(m_stopButton, &QPushButton::clicked, this, &KfindDlg::stopSearch);
    connect(m_saveAsButton, &QPushButton::clicked, win, &KFindTreeView::saveResults);
    connect(m_ignoreListButton, &QPushButton::clicked, this, &KfindDlg::showIgnoreListDialog);
    connect(m_settingsButton, &QPushButton::clicked, this, &KfindDlg::showSettingsDialog);
    connect(m_showThumbnailsCb, &QCheckBox::toggled, win, &KFindTreeView::setThumbnailsEnabled);
    connect(m_iconsModeCb, &QCheckBox::toggled, this, &KfindDlg::setIconsModeEnabled);

    // Restore the last-used Details/Icons choice. Done after the connect()
    // above (rather than via setChecked() at construction) so that a
    // persisted "true" actually flips m_resultsStack over to m_iconView;
    // setChecked() before the signal is connected would silently no-op.
    {
        const KConfigGroup settingsGroup(KSharedConfig::openConfig(), QStringLiteral("Settings"));
        m_iconsModeCb->setChecked(settingsGroup.readEntry("IconsMode", false));
    }

    connect(buttonBox->button(QDialogButtonBox::Close), &QPushButton::clicked, this, &KfindDlg::finishAndClose);

    connect(win, &KFindTreeView::resultSelected, this, &KfindDlg::resultSelected);

    query = new KQuery(frame);
    connect(query, &KQuery::result, this, &KfindDlg::slotResult);
    connect(query, &KQuery::foundFileList, this, &KfindDlg::addFiles);

#if KXMLGUI_VERSION >= QT_VERSION_CHECK(6, 9, 0)
    auto helpMenu = new KHelpMenu(this, KAboutData::applicationData());
    helpMenu->setShowWhatsThis(true);
#else
    auto helpMenu = new KHelpMenu(this, KAboutData::applicationData(), true);
#endif
    buttonBox->button(QDialogButtonBox::Help)->setMenu(helpMenu->menu());
    dirwatch = nullptr;
    
    setFocus();
}

KfindDlg::~KfindDlg()
{
    stopSearch();

    delete dirwatch;
}

void KfindDlg::finishAndClose()
{
    //Stop the current search and closes the dialog
    stopSearch();
    close();
}

void KfindDlg::setProgressMsg(const QString &msg)
{
    m_labelProgress->setText(msg);
}

void KfindDlg::setStatusMsg(const QString &msg)
{
    m_labelStatus->setText(msg);
}

void KfindDlg::startSearch()
{
    tabWidget->setQuery(query);

    KConfigGroup settingsGroup(KSharedConfig::openConfig(), QStringLiteral("Settings"));
    if (settingsGroup.readEntry("RememberLastFolder", false)) {
        settingsGroup.writePathEntry("LastFolder", query->url().toLocalFile());
        settingsGroup.sync();
    }

    isResultReported = false;

    // Reset count - use the same i18n as below
    setProgressMsg(i18n("0 items found"));

    Q_EMIT resultSelected(false);
    Q_EMIT haveResults(false);

    m_findButton->setEnabled(false); // Disable "Find"
    m_stopButton->setEnabled(true); // Enable "Stop"
    m_saveAsButton->setEnabled(false); // Disable "Save As..."

    delete dirwatch;
    dirwatch = new KDirWatch();
    connect(dirwatch, &KDirWatch::created, this, &KfindDlg::slotNewItems);
    connect(dirwatch, &KDirWatch::deleted, this, &KfindDlg::slotDeleteItem);
    dirwatch->addDir(query->url().toLocalFile(), KDirWatch::WatchFiles);

#if 0
    // waba: Watching for updates is disabled for now because even with FAM it causes too
    // much problems. See BR68220, BR77854, BR77846, BR79512 and BR85802
    // There are 3 problems:
    // 1) addDir() keeps looping on recursive symlinks
    // 2) addDir() scans all subdirectories, so it basically does the same as the process that
    // is started by KQuery but in-process, undoing the advantages of using a separate find process
    // A solution could be to let KQuery Q_EMIT all the directories it has searched in.
    // Either way, putting dirwatchers on a whole file system is probably just too much.
    // 3) FAM has a tendency to deadlock with so many files (See BR77854) This has hopefully
    // been fixed in KDirWatch, but that has not yet been confirmed.

    //Getting a list of all subdirs
    if (tabWidget->isSearchRecursive() && (dirwatch->internalMethod() == KDirWatch::FAM)) {
        const QStringList subdirs = getAllSubdirs(query->url().path());
        for (QStringList::const_iterator it = subdirs.constBegin(); it != subdirs.constEnd(); ++it) {
            dirwatch->addDir(*it, true);
        }
    }
#endif

    win->beginSearch(query->url());
    tabWidget->beginSearch();

    setStatusMsg(i18n("Searching..."));
    query->start();
}

void KfindDlg::stopSearch()
{
    query->kill();
}

void KfindDlg::newSearch()
{
    // WABA: Not used any longer?
    stopSearch();

    tabWidget->setDefaults();

    Q_EMIT haveResults(false);
    Q_EMIT resultSelected(false);

    setFocus();
}

void KfindDlg::slotResult(int errorCode)
{
    if (errorCode == 0) {
        setStatusMsg(i18nc("the application is currently idle, there is no active search", "Idle."));
    } else if (errorCode == KIO::ERR_USER_CANCELED) {
        setStatusMsg(i18n("Canceled."));
    } else if (errorCode == KIO::ERR_MALFORMED_URL) {
        setStatusMsg(i18n("Error."));
        KMessageBox::error(this, i18n("Please specify an absolute path in the \"Look in\" box."));
    } else if (errorCode == KIO::ERR_DOES_NOT_EXIST) {
        setStatusMsg(i18n("Error."));
        KMessageBox::error(this, i18n("Could not find the specified folder."));
    } else {
        setStatusMsg(i18n("Error."));
    }

    m_findButton->setEnabled(true); // Enable "Find"
    m_stopButton->setEnabled(false); // Disable "Stop"
    m_saveAsButton->setEnabled(true); // Enable "Save As..."

    win->endSearch();
    tabWidget->endSearch();
    setFocus();
}

void KfindDlg::addFiles(const QList< QPair<KFileItem, QString> > &pairs)
{
    win->insertItems(pairs);

    if (!isResultReported) {
        Q_EMIT haveResults(true);
        isResultReported = true;
    }

    const QString str = i18np("one item found", "%1 items found", win->itemCount());
    setProgressMsg(str);
}

void KfindDlg::setFocus()
{
    tabWidget->setFocus();
}

void KfindDlg::copySelection()
{
    win->copySelection();
}

void KfindDlg::about()
{
    KAboutApplicationDialog dlg(KAboutData::applicationData(), KAboutApplicationDialog::NoOptions, this);
    dlg.exec();
}

void KfindDlg::slotDeleteItem(const QString &file)
{
    win->removeItem(QUrl::fromLocalFile(file));

    const QString str = i18np("one item found", "%1 items found", win->itemCount());
    setProgressMsg(str);
}

void KfindDlg::slotNewItems(const QString &file)
{
    const QUrl url = QUrl::fromLocalFile(file);

    if (query->url().isParentOf(url)) {
        if (!win->isInserted(url)) {
            query->slotListEntries(QStringList() << file);
        }
    }
}

QStringList KfindDlg::getAllSubdirs(QDir d)
{
    d.setFilter(QDir::Dirs);
    const QStringList dirs = d.entryList(QDir::NoDotAndDotDot);
    QStringList subdirs;
    subdirs.reserve(dirs.size());

    for (const auto &dir : dirs) {
        subdirs.append(d.path() + QLatin1Char('/') + dir);
        subdirs += getAllSubdirs(QDir(d.path() + QLatin1Char('/') + dir));
    }
    return subdirs;
}

void KfindDlg::showIgnoreListDialog()
{
    QDialog dialog(this);
    dialog.setWindowTitle(i18nc("@title:window", "Ignore List"));
    dialog.setMinimumSize(400, 300);
    
    QVBoxLayout *layout = new QVBoxLayout(&dialog);
    
    // Info label
    QLabel *infoLabel = new QLabel(&dialog);
    infoLabel->setText(i18nc("@info", "Patterns to ignore in search results. Supports gitignore-style wildcards:\n"
                              "**  - matches any directories recursively\n"
                              "*   - matches any characters except /\n"
                              "?   - matches single character"));
    infoLabel->setWordWrap(true);
    layout->addWidget(infoLabel);
    
    // List widget for patterns
    QListWidget *listWidget = new QListWidget(&dialog);
    listWidget->setSelectionMode(QAbstractItemView::SingleSelection);
    listWidget->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed);
    
    // Load existing patterns
    IgnoreList *ignoreList = IgnoreList::instance();
    QStringList patterns = ignoreList->patterns();
    for (const QString &pattern : patterns) {
        listWidget->addItem(pattern);
    }
    layout->addWidget(listWidget);
    
    // Buttons layout
    QHBoxLayout *buttonLayout = new QHBoxLayout();
    
    QPushButton *addButton = new QPushButton(i18nc("@action:button", "Add..."), &dialog);
    addButton->setIcon(QIcon::fromTheme(QStringLiteral("list-add")));
    
    QPushButton *removeButton = new QPushButton(i18nc("@action:button", "Remove"), &dialog);
    removeButton->setIcon(QIcon::fromTheme(QStringLiteral("list-remove")));
    removeButton->setEnabled(false);
    
    QPushButton *editButton = new QPushButton(i18nc("@action:button", "Edit..."), &dialog);
    editButton->setIcon(QIcon::fromTheme(QStringLiteral("document-edit")));
    editButton->setEnabled(false);
    
    buttonLayout->addWidget(addButton);
    buttonLayout->addWidget(removeButton);
    buttonLayout->addWidget(editButton);
    buttonLayout->addStretch();
    layout->addLayout(buttonLayout);
    
    // Enable/disable buttons based on selection
    connect(listWidget, &QListWidget::itemSelectionChanged, &dialog, [listWidget, removeButton, editButton]() {
        bool hasSelection = listWidget->currentItem() != nullptr;
        removeButton->setEnabled(hasSelection);
        editButton->setEnabled(hasSelection);
    });
    
    // Add button
    connect(addButton, &QPushButton::clicked, &dialog, [listWidget]() {
        bool ok;
        QString pattern = QInputDialog::getText(listWidget, 
            i18nc("@title:window", "Add Ignore Pattern"),
            i18nc("@label:textbox", "Pattern:"),
            QLineEdit::Normal, QString(), &ok);
        if (ok && !pattern.isEmpty()) {
            listWidget->addItem(pattern);
        }
    });
    
    // Remove button
    connect(removeButton, &QPushButton::clicked, &dialog, [listWidget]() {
        QListWidgetItem *item = listWidget->currentItem();
        if (item) {
            delete listWidget->takeItem(listWidget->row(item));
        }
    });
    
    // Edit button
    connect(editButton, &QPushButton::clicked, &dialog, [listWidget]() {
        QListWidgetItem *item = listWidget->currentItem();
        if (item) {
            bool ok;
            QString newPattern = QInputDialog::getText(listWidget,
                i18nc("@title:window", "Edit Ignore Pattern"),
                i18nc("@label:textbox", "Pattern:"),
                QLineEdit::Normal, item->text(), &ok);
            if (ok && !newPattern.isEmpty()) {
                item->setText(newPattern);
            }
        }
    });
    
    // Dialog buttons
    QDialogButtonBox *dialogButtonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    layout->addWidget(dialogButtonBox);
    
    connect(dialogButtonBox, &QDialogButtonBox::accepted, &dialog, [&dialog, listWidget, ignoreList, this]() {
        // Save patterns
        QStringList newPatterns;
        for (int i = 0; i < listWidget->count(); ++i) {
            QString pattern = listWidget->item(i)->text().trimmed();
            if (!pattern.isEmpty()) {
                newPatterns.append(pattern);
            }
        }
        ignoreList->setPatterns(newPatterns);
        win->recheckIgnoreList();
        dialog.accept();
    });
    
    connect(dialogButtonBox, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    
    dialog.exec();
}

void KfindDlg::showSettingsDialog()
{
    KConfigGroup settingsGroup(KSharedConfig::openConfig(), QStringLiteral("Settings"));

    QDialog dialog(this);
    dialog.setWindowTitle(i18nc("@title:window", "Settings"));
    dialog.setMinimumWidth(650);

    QVBoxLayout *layout = new QVBoxLayout(&dialog);

    QLabel *alwaysStartInLabel = new QLabel(i18nc("@label:textbox", "Always start in:"), &dialog);
    layout->addWidget(alwaysStartInLabel);

    QHBoxLayout *alwaysStartInLayout = new QHBoxLayout();
    QLineEdit *alwaysStartInEdit = new QLineEdit(&dialog);
    alwaysStartInEdit->setText(settingsGroup.readPathEntry("AlwaysStartIn", QString()));
    alwaysStartInEdit->setPlaceholderText(i18nc("@info:placeholder", "(leave empty to not force a folder)"));
    alwaysStartInEdit->setMinimumWidth(550);
    alwaysStartInEdit->setMinimumHeight(36);
    QPushButton *browseButton = new QPushButton(i18nc("@action:button", "Browse..."), &dialog);
    alwaysStartInLayout->addWidget(alwaysStartInEdit);
    alwaysStartInLayout->addSpacing(12);
    alwaysStartInLayout->addWidget(browseButton);
    layout->addLayout(alwaysStartInLayout);

    connect(browseButton, &QPushButton::clicked, &dialog, [&dialog, alwaysStartInEdit]() {
        const QString dir = QFileDialog::getExistingDirectory(&dialog, i18nc("@title:window", "Select Folder"), alwaysStartInEdit->text());
        if (!dir.isEmpty()) {
            alwaysStartInEdit->setText(dir);
        }
    });

    QCheckBox *rememberLastFolderCb = new QCheckBox(i18nc("@option:check", "Remember last used folder"), &dialog);
    rememberLastFolderCb->setChecked(settingsGroup.readEntry("RememberLastFolder", false));
    layout->addWidget(rememberLastFolderCb);

    QLabel *infoLabel = new QLabel(i18nc("@info", "If both are set, \"Always start in\" takes priority over the remembered folder."), &dialog);
    infoLabel->setWordWrap(true);
    layout->addWidget(infoLabel);

    QDialogButtonBox *dialogButtonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    layout->addWidget(dialogButtonBox);

    connect(dialogButtonBox, &QDialogButtonBox::accepted, &dialog, [&dialog, alwaysStartInEdit, rememberLastFolderCb, settingsGroup]() mutable {
        settingsGroup.writePathEntry("AlwaysStartIn", alwaysStartInEdit->text().trimmed());
        settingsGroup.writeEntry("RememberLastFolder", rememberLastFolderCb->isChecked());
        settingsGroup.sync();
        dialog.accept();
    });

    connect(dialogButtonBox, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    dialog.exec();
}

void KfindDlg::setIconsModeEnabled(bool enabled)
{
    m_resultsStack->setCurrentWidget(enabled ? static_cast<QWidget *>(m_iconView) : static_cast<QWidget *>(win));

    KConfigGroup settingsGroup(KSharedConfig::openConfig(), QStringLiteral("Settings"));
    settingsGroup.writeEntry("IconsMode", enabled);
    settingsGroup.sync();
}

#include "moc_kfinddlg.cpp"
