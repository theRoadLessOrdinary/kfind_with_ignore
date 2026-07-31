# KFind Ignore Functionality - Implementation Summary

This document describes all changes made to add the "Ignore" functionality to KFind.

## New Files Created

### 1. `src/ignorelist.h` (NEW FILE)
- Header file for the IgnoreList singleton class
- Manages ignore patterns with gitignore-style wildcard support
- Key methods:
  - `instance()` - Singleton accessor
  - `load()` / `save()` - Persistence to `~/.config/kfind/ignored`
  - `addPattern()` / `removePattern()` / `setPatterns()` - Pattern management
  - `matches()` / `matchesPath()` - Pattern matching
  - `generatePathHierarchy()` - Generate path options for context menu

### 2. `src/ignorelist.cpp` (NEW FILE)
- Implementation of IgnoreList class
- Supports wildcards: `**` (recursive), `*` (any except /), `?` (single char)
- Pattern matching using QRegularExpression

---

## Modified Files

### 3. `src/CMakeLists.txt`
**Line 1:** Added `ignorelist.cpp` and `ignorelist.h` to target_sources

```cmake
# BEFORE:
target_sources(kfind PRIVATE kfinddlg.cpp
    kfinddlg.h
    ...
    main.cpp)

# AFTER:
target_sources(kfind PRIVATE kfinddlg.cpp
    kfinddlg.h
    ...
    ignorelist.cpp
    ignorelist.h
    main.cpp)
```

---

### 4. `src/kfindtreeview.h`
**After line 73 (in private Q_SLOTS section):** Added new slot declarations

```cpp
// INSERTION POINT: After line 73 (after openContainingFolder();)
void showIgnoreMenu(const QPoint &pos);
void addToIgnoreList(const QString &pattern);
```

---

### 5. `src/kfindtreeview.cpp`

**Line 11:** Added include for ignorelist.h
```cpp
// INSERTION POINT: After line 10
#include "ignorelist.h"
```

**Lines 673-682:** Modified contextMenuRequested to add "Ignore..." action
```cpp
// INSERTION POINT: After line 678 (after properties action, before m_contextMenu->exec)
// Replace the ending of contextMenuRequested function:

// Ignore... submenu (only for single selection of local files)
if (fileList.count() == 1 && fileList.first().isLocalFile()) {
    m_contextMenu->addSeparator();
    QAction *ignoreAction = new QAction(i18nc("@action:incontextmenu", "Ignore..."), this);
    connect(ignoreAction, &QAction::triggered, this, [this, p]() {
        showIgnoreMenu(p);
    });
    m_contextMenu->addAction(ignoreAction);
}

m_contextMenu->exec(this->mapToGlobal(p));
```

**Before line 687 (before `//END KFindTreeView`):** Added new methods
```cpp
// INSERTION POINT: Before the `//END KFindTreeView` comment and `#include "moc_kfindtreeview.cpp"`

void KFindTreeView::showIgnoreMenu(const QPoint &pos)
{
    const auto fileList = selectedFileItems();
    if (fileList.isEmpty() || fileList.count() > 1) {
        return;
    }
    
    const KFileItem &item = fileList.first();
    if (!item.isLocalFile()) {
        return;
    }
    
    QString path = item.localPath();
    
    // Get the directory if it's a file, or the path itself if it's a directory
    QString pathToUse;
    if (item.isDir()) {
        pathToUse = path;
    } else {
        // For files, use the parent directory
        pathToUse = QFileInfo(path).path();
    }
    
    // Generate path hierarchy
    IgnoreList *ignoreList = IgnoreList::instance();
    QStringList hierarchy = ignoreList->generatePathHierarchy(pathToUse);
    
    if (hierarchy.isEmpty()) {
        return;
    }
    
    // Create submenu
    QMenu ignoreMenu(this);
    ignoreMenu.setTitle(i18nc("@title:menu", "Ignore"));
    
    for (const QString &pathOption : hierarchy) {
        QString displayPath = pathOption;
        // Add trailing slash for directories to make it clear
        if (!displayPath.endsWith(QLatin1Char('/'))) {
            displayPath += QLatin1Char('/');
        }
        QAction *action = ignoreMenu.addAction(displayPath);
        connect(action, &QAction::triggered, this, [this, pathOption]() {
            addToIgnoreList(pathOption);
        });
    }
    
    // Show the menu at the cursor position
    ignoreMenu.exec(this->mapToGlobal(pos));
}

void KFindTreeView::addToIgnoreList(const QString &pattern)
{
    // Add trailing slash for directory patterns
    QString fullPattern = pattern;
    if (!fullPattern.endsWith(QLatin1Char('/'))) {
        fullPattern += QLatin1Char('/');
    }
    
    IgnoreList::instance()->addPattern(fullPattern);
    
    // Remove matching items from current results
    QList<KFindItem> itemList = m_model->getItemList();
    QList<QUrl> urlsToRemove;
    
    for (const KFindItem &item : itemList) {
        if (IgnoreList::instance()->matches(item.getFileItem().url())) {
            urlsToRemove.append(item.getFileItem().url());
        }
    }
    
    // Remove items from the model
    for (const QUrl &url : urlsToRemove) {
        m_model->removeItem(url);
    }
    
    // Update progress message
    const QString str = i18np("one item found", "%1 items found", m_model->rowCount());
    m_kfindDialog->setProgressMsg(str);
}
```

---

### 6. `src/kfinddlg.h`
**After line 55 (in private section):** Added button member
```cpp
// INSERTION POINT: After m_saveAsButton declaration
QPushButton *m_ignoreListButton = nullptr;
```

**After line 48 (in public Q_SLOTS section):** Added slot declaration
```cpp
// INSERTION POINT: After finishAndClose();
void showIgnoreListDialog();
```

---

### 7. `src/kfinddlg.cpp`
**Line 12:** Added includes
```cpp
// INSERTION POINT: After existing includes
#include <QDialog>
#include <QVBoxLayout>
#include <QListWidget>
#include <QLineEdit>
#include <QInputDialog>
#include <QLabel>
```

**Line 30:** Added include for ignorelist.h
```cpp
// INSERTION POINT: After kfindtreeview.h include
#include "ignorelist.h"
```

**Lines 67-68:** Added button creation and setup (after m_saveAsButton)
```cpp
// INSERTION POINT: After m_saveAsButton setup
m_ignoreListButton = new QPushButton;
buttonBox->addButton(m_ignoreListButton, QDialogButtonBox::ActionRole);
m_ignoreListButton->setText(i18nc("@action:button", "Ignore List..."));
m_ignoreListButton->setIcon(QIcon::fromTheme(QStringLiteral("dialog-cancel")));
m_ignoreListButton->setEnabled(true); // Enable "Ignore List..."
```

**Line 85:** Added signal connection
```cpp
// INSERTION POINT: After m_saveAsButton connection
connect(m_ignoreListButton, &QPushButton::clicked, this, &KfindDlg::showIgnoreListDialog);
```

**Before line 241 (before `#include "moc_kfinddlg.cpp"`):** Added showIgnoreListDialog implementation
```cpp
// INSERTION POINT: Before the moc include at the end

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
    
    connect(dialogButtonBox, &QDialogButtonBox::accepted, &dialog, [&dialog, listWidget, ignoreList]() {
        // Save patterns
        QStringList newPatterns;
        for (int i = 0; i < listWidget->count(); ++i) {
            QString pattern = listWidget->item(i)->text().trimmed();
            if (!pattern.isEmpty()) {
                newPatterns.append(pattern);
            }
        }
        ignoreList->setPatterns(newPatterns);
        dialog.accept();
    });
    
    connect(dialogButtonBox, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    
    dialog.exec();
}
```

---

### 8. `src/kquery.cpp`
**Line 10:** Added include for ignorelist.h
```cpp
// INSERTION POINT: After kfind_debug.h include
#include "ignorelist.h"
```

**Line 220:** Added ignore check in processQuery (after hidden files check)
```cpp
// INSERTION POINT: After the hidden files check (around line 219)
// Check against ignore list
if (file.isLocalFile() && IgnoreList::instance()->matches(file.url())) {
    return;
}
```

---

## Usage

### Ignore patterns are stored in: `~/.config/kfind/ignored`

### Supported pattern formats:
- `**/cache/` - Match any "cache" directory at any depth
- `*.asp` - Match all .asp files
- `**/cache/*.asp` - Match .asp files in any cache directory
- `wwwroot/cache/` - Match specific path

### Context Menu "Ignore..."
Right-click on a search result to see an "Ignore..." submenu with path hierarchy options.

### "Ignore List..." Button
Click the "Ignore List..." button to open a dialog for managing ignore patterns.