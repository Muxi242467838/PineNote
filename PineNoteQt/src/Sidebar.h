// Copyright (c) 2026 zaxen
// 固定导航、目录扫描和侧栏切换。
#ifndef _PINENOTE_SIDEBAR_H_
#define _PINENOTE_SIDEBAR_H_
#include "Preferences.h"

class Sidebar : public QWidget
{
    QStackedWidget *m_pStack=nullptr;
    QList<QToolButton*> m_lstTabs;
    QToolButton *m_pGear=nullptr;
    QListView *m_pFiles=nullptr;
    QStringListModel *m_pNames=nullptr;
    QSortFilterProxyModel *m_pFilter=nullptr;
    QLineEdit *m_pSearch=nullptr;
    QLabel *m_pHint=nullptr;
    QLabel *m_pFileTitle=nullptr;
    QString m_strFolder;
    using FolderScan=QFutureWatcher<QPair<bool,QStringList>>;
    FolderScan *activeScan=nullptr;
    QStringList m_lstIcons;
    QStringList m_lstNames={"笔记大纲","本地文件","好友列表","好友消息"};

    void CountFiles()
    {
        m_pFileTitle->setText("本地文件   "+QString::number(m_pFilter->rowCount()));
    }

    // 刷新时文件可能插入到列表前方，用文件名找回选中项和视口首行。
    void updateFiles(const QStringList &names) {
        if (m_pNames->stringList()==names) {
            return;
        }
        const auto selected=m_pFiles->currentIndex().data().toString();
        const auto top=m_pFiles->indexAt(QPoint(2,0)).data().toString();
        auto bar=m_pFiles->verticalScrollBar();
        const int offset=bar->value();
        m_pNames->setStringList(names);
        CountFiles();

        auto locate=[&](const QString &name) -> QModelIndex {
            const int row=name.isEmpty()?-1:int(names.indexOf(name));
            if (row<0) {
                return {};
            }
            return m_pFilter->mapFromSource(m_pNames->index(row));
        };
        const auto current=locate(selected);
        if (current.isValid()) {
            m_pFiles->setCurrentIndex(current);
        }
        const auto anchor=locate(top);
        if (anchor.isValid()) {
            m_pFiles->scrollTo(anchor,QAbstractItemView::PositionAtTop);
        } else {
            bar->setValue(offset);
        }
    }

    // 筛选后的行号与原列表不同，直接用当前条目的文件名定位。
    void OpenIndex(const QModelIndex &_objIndex)
    {
        if (!_objIndex.isValid()||m_strFolder.isEmpty()||!m_fnOpen)
        {
            return;
        }
        const auto c_strName=_objIndex.data().toString();
        if (!c_strName.isEmpty())
        {
            m_fnOpen(QDir(m_strFolder).absoluteFilePath(c_strName));
        }
    }

    void BuildFiles()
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
        m_pSearch->setPlaceholderText("筛选文件名");
        m_pSearch->setClearButtonEnabled(true);
        pColumn->addWidget(m_pSearch);
        m_pHint=new QLabel("请先选择笔记目录",pPage);
        pColumn->addWidget(m_pHint);
        m_pFiles=new QListView(pPage);
        m_pFiles->setObjectName("fileList");
        m_pFiles->setUniformItemSizes(true);
        m_pFiles->setEditTriggers(QAbstractItemView::NoEditTriggers);
        m_pFiles->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        // 搜索只过滤已有文件名，切换目录和手动刷新时才访问磁盘。
        m_pNames=new QStringListModel(this);
        m_pFilter=new QSortFilterProxyModel(this);
        m_pFilter->setSourceModel(m_pNames);
        m_pFilter->setFilterCaseSensitivity(Qt::CaseInsensitive);
        m_pFiles->setModel(m_pFilter);
        pColumn->addWidget(m_pFiles,1);
        auto *pChoose=new QPushButton("选择文件夹",pPage);
        pChoose->setObjectName("primary");
        pColumn->addWidget(pChoose);
        connect(pChoose,&QPushButton::clicked,this,[this]()
        {
            const auto c_strDir=QFileDialog::getExistingDirectory(this,"选择笔记目录",m_strFolder);
            if (!c_strDir.isEmpty())
            {
                m_pSearch->clear();
                Browse(c_strDir);
                if (m_fnFolder)
                {
                    m_fnFolder(c_strDir);
                }
            }
        });
        connect(pRefresh,&QPushButton::clicked,this,[this]()
        {
            Browse(m_strFolder);
        });
        connect(m_pSearch,&QLineEdit::textChanged,this,[this](const QString &_strFilter)
        {
            m_pFilter->setFilterFixedString(_strFilter.trimmed());
            CountFiles();
        });
        connect(m_pSearch,&QLineEdit::returnPressed,this,[this]()
        {
            OpenIndex(m_pFilter->index(0,0));
        });
        connect(m_pFiles,&QListView::activated,this,&Sidebar::OpenIndex);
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
    QList<QListWidget*> m_lstContacts;
    // 四个页面共用固定宽度，切换面板时正文不重新换行。
    Sidebar(QWidget *_pOutline,QWidget *_pParent):QWidget(_pParent)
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
        m_pStack->setFixedWidth(221);
        m_pStack->addWidget(_pOutline);
        BuildFiles();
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
            auto *pList=new QListWidget(pPage);
            pColumn->addWidget(pList,1);
            m_lstContacts.append(pList);
            m_pStack->addWidget(pPage);
        }
        pLayout->addWidget(m_pStack);
        setFixedWidth(pStrip->width()+m_pStack->width());
        m_lstTabs.first()->setChecked(true);
        m_lstIcons=ReadText(":/navigation.txt").split('\n',Qt::SkipEmptyParts);
    }

    void Recolor(const Theme &_objTheme)
    {
        for (int n=0;n<m_lstTabs.size();++n)
        {
            m_lstTabs[n]->setIcon(QIcon(Sprite(m_lstIcons.value(n).trimmed(),_objTheme.m_clrInk,_objTheme.m_clrAccent)));
        }
        m_pGear->setIcon(QIcon(Sprite(m_lstIcons.value(5).trimmed(),_objTheme.m_clrInk,_objTheme.m_clrAccent)));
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
        setFixedWidth(m_pGear->parentWidget()->width()+(c_bOpen?m_pStack->width():0));
        m_pStack->setVisible(c_bOpen);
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
            return qMakePair(objDir.exists()&&objDir.isReadable(),objDir.entryList(c_lstTypes,QDir::Files|QDir::Readable,QDir::Name|QDir::IgnoreCase));
        }));
    }
};
#endif // _PINENOTE_SIDEBAR_H_
