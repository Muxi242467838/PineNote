// Copyright (c) 2026 zaxen
// 固定导航、目录扫描和侧栏切换。
#ifndef _PINENOTE_SIDEBAR_H_
#define _PINENOTE_SIDEBAR_H_
#include "Preferences.h"

class Sidebar : public QWidget
{
    QStackedWidget *m_pStack=nullptr;
    QWidget *grip=nullptr;
    int preferredWidth=Preferences::defaultSidebar;
    int widthLimit=Preferences::maxSidebar;
    int startX=0;
    int startWidth=0;
    bool dragging=false;

    void layoutSidebar() {
        const int width=qMin(preferredWidth,widthLimit);
        const bool open=!m_pStack->isHidden();
        m_pStack->setFixedWidth(width);
        grip->setVisible(open);
        setFixedWidth(m_pGear->parentWidget()->width()+(open?width+grip->width():0));
    }

    void dragTo(int x) {
        const int width=qBound(Preferences::minSidebar,startWidth+x-startX,widthLimit);
        if (width!=m_pStack->width()) {
            preferredWidth=width;
            layoutSidebar();
        }
    }

    void finishDrag() {
        dragging=false;
        if (widthChanged) {
            widthChanged(preferredWidth);
        }
    }
    QList<QToolButton*> m_lstTabs;
    QToolButton *m_pGear=nullptr;
    QTreeView *m_pFiles=nullptr;
    QStandardItemModel *m_pNames=nullptr;
    QStringList paths;
    QHash<QString,QStandardItem*> nodes;
    QSet<QString> expandedFolders;
    QIcon folderIcon;
    bool filtering=false;
    QSortFilterProxyModel *m_pFilter=nullptr;
    QLineEdit *m_pSearch=nullptr;
    QLabel *m_pHint=nullptr;
    QLabel *m_pFileTitle=nullptr;
    QString m_strFolder;
    using FolderScan=QFutureWatcher<QPair<bool,QStringList>>;
    FolderScan *activeScan=nullptr;
    QStringList m_lstIcons;
    QStringList m_lstNames={"笔记大纲","本地文件","好友列表","好友消息"};

    void CountFiles() {
        const auto query=m_pSearch->text().trimmed();
        const auto count=query.isEmpty()?paths.size():std::count_if(paths.cbegin(),paths.cend(),[&](const QString &path) {
            return path.contains(query,Qt::CaseInsensitive);
        });
        m_pFileTitle->setText("本地文件   "+QString::number(count));
    }

    QModelIndex locate(const QString &path) const {
        auto item=nodes.value(path);
        return item?m_pFilter->mapFromSource(item->index()):QModelIndex();
    }

    void restoreFolders() {
        if (filtering) {
            m_pFiles->expandAll();
        } else {
            const QSignalBlocker blocker(m_pFiles);
            m_pFiles->collapseAll();
            for (const auto &path:expandedFolders) {
                m_pFiles->setExpanded(locate(path),true);
            }
        }
        CountFiles();
    }

    // 显示短文件名，搜索、选中和打开均使用相对路径，避免子目录重名冲突。
    void updateFiles(const QStringList &names) {
        if (paths==names) {
            return;
        }
        const auto selected=m_pFiles->currentIndex().data(Qt::UserRole).toString();
        const auto top=m_pFiles->indexAt(QPoint(2,0)).data(Qt::UserRole).toString();
        const int offset=m_pFiles->verticalScrollBar()->value();
        paths=names;
        nodes.clear();
        auto model=new QStandardItemModel(this);
        auto root=model->invisibleRootItem();
        auto add=[&](QStandardItem *parent,const QString &path,bool folder) {
            auto item=new QStandardItem(path.section('/',-1));
            item->setData(path,Qt::UserRole);
            item->setToolTip(QDir::toNativeSeparators(path));
            if (folder) {
                item->setIcon(folderIcon);
            }
            parent->appendRow(item);
            nodes.insert(path,item);
            return item;
        };
        // 先建目录再挂文件，每层都保持目录在前。整棵树建好后只更新一次视图。
        for (const auto &path:paths) {
            auto parent=root;
            for (auto pos=path.indexOf('/');pos>=0;pos=path.indexOf('/',pos+1)) {
                const auto dir=path.left(pos);
                auto known=nodes.value(dir);
                parent=known?known:add(parent,dir,true);
            }
        }
        for (const auto &path:paths) {
            const auto split=path.lastIndexOf('/');
            add(split<0?root:nodes.value(path.left(split)),path,false);
        }
        auto old=m_pNames;
        m_pNames=model;
        m_pFilter->setSourceModel(model);
        delete old;
        restoreFolders();
        const auto current=locate(selected);
        if (current.isValid()) {
            m_pFiles->selectionModel()->setCurrentIndex(current,QItemSelectionModel::ClearAndSelect);
        }
        const auto anchor=locate(top);
        if (anchor.isValid()) {
            m_pFiles->scrollTo(anchor,QAbstractItemView::PositionAtTop);
        } else {
            m_pFiles->verticalScrollBar()->setValue(offset);
        }
    }

    void OpenIndex(const QModelIndex &index) {
        if (index.isValid()&&!m_pFilter->hasChildren(index)&&!m_strFolder.isEmpty()&&m_fnOpen) {
            m_fnOpen(QDir(m_strFolder).absoluteFilePath(index.data(Qt::UserRole).toString()));
        }
    }
    void BuildFiles(const Theme &theme)
    {
        auto *pPage=new QWidget(m_pStack);
        auto *pColumn=new QVBoxLayout(pPage);
        auto *pTop=new QHBoxLayout();
        m_pFileTitle=new QLabel("本地文件   0",pPage);
        m_pFileTitle->setObjectName("heading");
        auto *pRefresh=new QPushButton("刷新",pPage);
        pTop->addWidget(m_pFileTitle,1);
        pTop->addWidget(pRefresh);
        pColumn->addLayout(pTop);
        m_pSearch=new QLineEdit(pPage);
        m_pSearch->setObjectName("fileSearch");
        m_pSearch->setPlaceholderText("搜索文件或目录");
        m_pSearch->setClearButtonEnabled(true);
        pColumn->addWidget(m_pSearch);
        m_pHint=new QLabel("请先选择笔记目录",pPage);
        pColumn->addWidget(m_pHint);
        m_pFiles=new PixelTree<QTreeView>(theme,pPage);
        m_pFiles->setObjectName("fileList");
        m_pFiles->setTextElideMode(Qt::ElideMiddle);
        m_pFiles->setHeaderHidden(true);
        m_pFiles->setUniformRowHeights(true);
        m_pFiles->setIndentation(18);
        m_pFiles->setExpandsOnDoubleClick(false);
        m_pFiles->setIconSize(QSize(16,16));
        m_pFiles->setEditTriggers(QAbstractItemView::NoEditTriggers);
        m_pFiles->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        // 搜索只过滤已有文件名，切换目录和手动刷新时才访问磁盘。
        m_pNames=new QStandardItemModel(this);
        m_pFilter=new QSortFilterProxyModel(this);
        m_pFilter->setFilterRole(Qt::UserRole);
        m_pFilter->setRecursiveFilteringEnabled(true);
        m_pFilter->setSourceModel(m_pNames);
        m_pFilter->setFilterCaseSensitivity(Qt::CaseInsensitive);
        m_pFiles->setModel(m_pFilter);
        pColumn->addWidget(m_pFiles,1);
        auto *pChoose=new QPushButton("打开文件夹",pPage);
        pChoose->setObjectName("primary");
        pColumn->addWidget(pChoose);
        connect(pChoose,&QPushButton::clicked,this,&Sidebar::chooseFolder);
        connect(pRefresh,&QPushButton::clicked,this,[this]()
        {
            Browse(m_strFolder);
        });
        connect(m_pSearch,&QLineEdit::textChanged,this,[this](const QString &_strFilter)
        {
            filtering=!_strFilter.trimmed().isEmpty();
            m_pFilter->setFilterFixedString(_strFilter.trimmed());
            restoreFolders();
        });
        connect(m_pSearch,&QLineEdit::returnPressed,this,[this]()
        {
            auto first=m_pFilter->index(0,0);
            while (first.isValid()&&m_pFilter->hasChildren(first)) {
                first=m_pFilter->index(0,0,first);
            }
            OpenIndex(first);
        });
        connect(m_pFiles,&QTreeView::clicked,this,[this](const QModelIndex &index) {
            if (m_pFilter->hasChildren(index)) {
                m_pFiles->setExpanded(index,!m_pFiles->isExpanded(index));
            }
        });
        connect(m_pFiles,&QTreeView::expanded,this,[this](const QModelIndex &index) {
            if (!filtering) {
                expandedFolders.insert(index.data(Qt::UserRole).toString());
            }
        });
        connect(m_pFiles,&QTreeView::collapsed,this,[this](const QModelIndex &index) {
            if (!filtering) {
                expandedFolders.remove(index.data(Qt::UserRole).toString());
            }
        });
        connect(m_pFiles,&QTreeView::activated,this,&Sidebar::OpenIndex);
        m_pStack->addWidget(pPage);
    }

public:
    std::function<void(const QString&)> m_fnOpen;
    std::function<void(const QString&)> m_fnFolder;
    std::function<void()> m_fnSettings;
    std::function<void(int)> m_fnSwitch;
    QList<QWidget*> notifications;
    void updateIndicators(bool requests,bool messages) {
        notifications[0]->setVisible(requests);
        notifications[1]->setVisible(messages);
    }
    QList<QLabel*> m_lstTitles;
    QList<QPushButton*> m_lstOpen;
    QLineEdit *friendSearch=nullptr;
    QList<QListWidget*> m_lstContacts;
    std::function<void(int)> widthChanged;

    void setPreferredWidth(int width) {
        preferredWidth=qBound(Preferences::minSidebar,width,Preferences::maxSidebar);
        layoutSidebar();
    }

    // 缩小窗口只临时限制侧栏宽度，重新放大时恢复拖拽值。
    void fitWindow(int available) {
        widthLimit=qBound(Preferences::minSidebar,available-m_pGear->parentWidget()->width()-grip->width()-280,Preferences::maxSidebar);
        layoutSidebar();
    }
    Sidebar(QWidget *_pOutline,QWidget *_pParent,const Theme &theme):QWidget(_pParent)
    {
        auto *pLayout=new QHBoxLayout(this);
        pLayout->setContentsMargins(0,0,0,0);
        pLayout->setSpacing(0);
        auto *pStrip=new QWidget(this);
        pStrip->setFixedWidth(52);
        auto *pRail=new QVBoxLayout(pStrip);
        pRail->setContentsMargins(5,3,5,5);
        pRail->setSpacing(5);
        for (int n=0;n<m_lstNames.size();++n)
        {
            auto *pButton=new QToolButton(pStrip);
            pButton->setToolTip(m_lstNames[n]);
            pButton->setAccessibleName(m_lstNames[n]);
            pButton->setFixedSize(42,42);
            pButton->setIconSize(QSize(18,18));
            pButton->setCheckable(true);
            pButton->setCursor(Qt::PointingHandCursor);
            connect(pButton,&QToolButton::clicked,this,[this,n]()
            {
                Navigate(n);
            });
            if (n>=2) {
                auto dot=new QFrame(pButton);
                dot->setAttribute(Qt::WA_TransparentForMouseEvents);
                dot->setFixedSize(9,9);
                dot->setObjectName("notificationDot");
                dot->move(28,5);
                dot->hide();
                notifications.append(dot);
            }
            m_lstTabs.append(pButton);
            pRail->addWidget(pButton);
        }
        pRail->addStretch(1);
        m_pGear=new QToolButton(pStrip);
        m_pGear->setToolTip("设置");
        m_pGear->setAccessibleName("设置");
        m_pGear->setCursor(Qt::PointingHandCursor);
        m_pGear->setFixedSize(42,42);
        m_pGear->setIconSize(QSize(18,18));
        connect(m_pGear,&QToolButton::clicked,this,[this]()
        {
            if (m_fnSettings)
            {
                m_fnSettings();
            }
        });
        pRail->addWidget(m_pGear);
        pLayout->addWidget(pStrip);
        m_pStack=new QStackedWidget(this);
        m_pStack->setObjectName("sidePages");
        // 只固定内容页的宽度，收起时保留导航栏。
        m_pStack->addWidget(_pOutline);
        BuildFiles(theme);
        for (int n=2;n<4;++n)
        {
            auto *pPage=new QWidget(m_pStack);
            auto *pColumn=new QVBoxLayout(pPage);
            auto *pHeading=new QLabel(m_lstNames[n]+"   0",pPage);
            pHeading->setObjectName("heading");
            pHeading->setMinimumHeight(35);
            pColumn->addWidget(pHeading);
            m_lstTitles.append(pHeading);
            auto *pOpen=new QPushButton("登录 / 注册",pPage);
            pOpen->setObjectName("primary");
            pColumn->addWidget(pOpen);
            m_lstOpen.append(pOpen);
            if (n==2) {
                friendSearch=new QLineEdit(pPage);
                friendSearch->setPlaceholderText("搜索好友昵称");
                friendSearch->setClearButtonEnabled(true);
                friendSearch->hide();
                pColumn->addWidget(friendSearch);
            }
            auto *pList=new QListWidget(pPage);
            pColumn->addWidget(pList,1);
            m_lstContacts.append(pList);
            m_pStack->addWidget(pPage);
        }
        pLayout->addWidget(m_pStack);
        grip=new QWidget(this);
        grip->setObjectName("sideGrip");
        grip->setToolTip("拖动调整侧栏宽度，双击恢复默认");
        grip->setFixedWidth(5);
        grip->setCursor(Qt::SizeHorCursor);
        grip->setAttribute(Qt::WA_Hover);
        grip->installEventFilter(this);
        pLayout->addWidget(grip);
        layoutSidebar();
        m_lstTabs.first()->setChecked(true);
        m_lstIcons=ReadText(":/navigation.txt").split('\n',Qt::SkipEmptyParts);
    }

    void Recolor(const Theme &_objTheme)
    {
        for (int n=0;n<m_lstTabs.size();++n)
        {
            m_lstTabs[n]->setIcon(QIcon(Sprite(m_lstIcons.value(n).trimmed(),_objTheme.m_clrInk,_objTheme.m_clrAccent)));
        }
        folderIcon=QIcon(new PixelIcon(m_lstIcons.value(1).trimmed(),_objTheme.m_clrAccent,_objTheme.m_clrMuted));
        for (auto item:nodes) {
            if (item->hasChildren()) {
                item->setIcon(folderIcon);
            }
        }
        m_pGear->setIcon(QIcon(Sprite(m_lstIcons.value(5).trimmed(),_objTheme.m_clrInk,_objTheme.m_clrAccent)));
    }

    void chooseFolder() {
        openFolder(QFileDialog::getExistingDirectory(this,"打开文件夹",m_strFolder));
    }

    void openFolder(const QString &folder) {
        if (folder.isEmpty()) {
            return;
        }
        m_pSearch->clear();
        if (m_fnFolder) {
            m_fnFolder(folder);
        }
        Browse(folder);
        // 重新选目录时保持文件页展开，避免触发同页点击收起。
        if (m_pStack->isHidden()||m_pStack->currentIndex()!=1) {
            Navigate(1);
        }
    }

    bool eventFilter(QObject *target,QEvent *event) override {
        if (target==grip) {
            const auto type=event->type();
            if (type==QEvent::MouseButtonPress||type==QEvent::MouseButtonDblClick||
                type==QEvent::MouseMove||type==QEvent::MouseButtonRelease) {
                auto mouse=static_cast<QMouseEvent*>(event);
                const int x=qRound(mouse->globalPosition().x());
                if (type==QEvent::MouseButtonDblClick&&mouse->button()==Qt::LeftButton) {
                    setPreferredWidth(Preferences::defaultSidebar);
                    finishDrag();
                    return true;
                }
                if (type==QEvent::MouseButtonPress&&mouse->button()==Qt::LeftButton) {
                    dragging=true;
                    startX=x;
                    startWidth=m_pStack->width();
                    return true;
                }
                if (dragging&&type==QEvent::MouseMove&&(mouse->buttons()&Qt::LeftButton)) {
                    dragTo(x);
                    return true;
                }
                if (dragging&&type==QEvent::MouseButtonRelease&&mouse->button()==Qt::LeftButton) {
                    dragTo(x);
                    finishDrag();
                    return true;
                }
            }
            return false;
        }
        return QWidget::eventFilter(target,event);
    }

    void togglePanel() {
        Navigate(m_pStack->currentIndex());
    }

    void setSettingsTip(const QString &text) {
        m_pGear->setToolTip(text);
    }

    // 再次点击当前页只收起面板，左侧导航始终可用。
    void Navigate(int _nPage)
    {
        if (_nPage<0||_nPage>=m_pStack->count())
        {
            return;
        }
        const bool c_bOpen=m_pStack->isHidden()||_nPage!=m_pStack->currentIndex();
        m_pStack->setCurrentIndex(_nPage);
        m_pStack->setVisible(c_bOpen);
        layoutSidebar();
        for (int n=0;n<m_lstTabs.size();++n)
        {
            m_lstTabs[n]->setChecked(c_bOpen&&_nPage==n);
        }
        if (m_fnSwitch)
        {
            m_fnSwitch(c_bOpen?_nPage:-1);
        }
    }

    // 同目录切页复用正在进行的扫描，保留旧列表直到确认有变化。换目录则立即隔离旧路径。
    void Browse(const QString &folder) {
        if (m_strFolder==folder&&activeScan) {
            return;
        }
        if (m_strFolder!=folder) {
            activeScan=nullptr;
            expandedFolders.clear();
            m_strFolder=folder;
            updateFiles({});
            m_pHint->setToolTip(QDir::toNativeSeparators(folder));
        }
        if (folder.isEmpty()) {
            m_pHint->setText("请先选择笔记目录");
            return;
        }
        if (!m_pNames->rowCount()) {
            m_pHint->setText("正在读取目录…");
        }

        auto *pWatcher=new FolderScan(this);
        activeScan=pWatcher;
        connect(pWatcher,&QFutureWatcherBase::finished,this,[this,pWatcher]() {
            pWatcher->deleteLater();
            if (activeScan!=pWatcher) {
                return;
            }
            activeScan=nullptr;
            const auto result=pWatcher->result();
            updateFiles(result.second);
            m_pHint->setText(result.first?(result.second.isEmpty()?"目录中没有笔记":"双击打开笔记"):"目录不可用，请重新选择");
        });
        pWatcher->setFuture(QtConcurrent::run([folder]() {
            QDir objDir(folder);
            const QStringList c_lstTypes={"*.md","*.markdown","*.txt"};
            QStringList names;
            if (!objDir.exists()||!objDir.isReadable()) {
                return qMakePair(false,names);
            }
            // 相对路径同时用于搜索和打开同名笔记，不跟随目录链接。
            using Flag=QDirListing::IteratorFlag;
            for (const auto &entry:QDirListing(objDir.absolutePath(),c_lstTypes,Flag::Recursive|Flag::FilesOnly)) {
                if (entry.isReadable()) {
                    names.append(objDir.relativeFilePath(entry.filePath()));
                }
            }
            names.sort(Qt::CaseInsensitive);
            return qMakePair(true,names);
        }));
    }
};
#endif // _PINENOTE_SIDEBAR_H_
