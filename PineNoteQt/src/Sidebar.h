/**
 * Copyright (c) 2026 zaxen
 * @file Sidebar.h
 * @brief 固定导航、目录扫描和侧栏切换
 * @author zaxen
 * @date 2026-12-26
 * @version 开发中
 * @note 固定导航、目录扫描和侧栏切换
 */
#ifndef _PINENOTE_SIDEBAR_H_ // 防止重复包含
#define _PINENOTE_SIDEBAR_H_ ///< 头文件保护
#include "Preferences.h" // 引入"Preferences.h"接口

class Sidebar : public QWidget ///< 常驻像素导航和固定宽度面板
{ // 开始处理
    QStackedWidget *m_pStack=nullptr; ///< 复用同一侧栏
    QList<QToolButton*> m_lstTabs; ///< 四个导航动作
    QToolButton *m_pGear=nullptr; ///< 底部设置
    QListView *m_pFiles=nullptr; ///< 文件列表
    QStringListModel *m_pNames=nullptr; ///< 文件名缓存
    QSortFilterProxyModel *m_pFilter=nullptr; ///< 只过滤内存结果
    QLineEdit *m_pSearch=nullptr; ///< 本地文件筛选
    QLabel *m_pHint=nullptr; ///< 目录状态
    QLabel *m_pFileTitle=nullptr; ///< 文件数量
    QString m_strFolder; ///< 当前目录
    int m_nRevision=0; ///< 忽略过期目录结果
    QStringList m_lstIcons; ///< 原版像素图
    QStringList m_lstNames={"笔记大纲","本地文件","好友列表","好友消息"}; ///< 固定导航顺序

    /**
     * @brief 更新文件计数
     * @return 无
     * @note 更新文件计数
     */
    void CountFiles()
    { // 开始处理
        m_pFileTitle->setText("本地文件   "+QString::number(m_pFilter->rowCount())); ///< 按过滤结果显示数量
    } // 结束当前作用域

    /**
     * @brief 根据过滤后行号打开笔记
     * @param [IN] _objIndex 选中文件
     * @return 无
     * @note 根据过滤后行号打开笔记
     */
    void OpenIndex(const QModelIndex &_objIndex)
    { // 开始处理
        if (!_objIndex.isValid()||m_strFolder.isEmpty()||!m_fnOpen) ///< 目录或回调尚未就绪
        { // 开始处理
            return; ///< 不操作
        } // 结束当前作用域
        const auto c_strName=_objIndex.data().toString(); ///< 获取文件名
        if (!c_strName.isEmpty()) ///< 检查空行
        { // 开始处理
            m_fnOpen(QDir(m_strFolder).absoluteFilePath(c_strName)); ///< 使用统一的未保存检查
        } // 结束当前作用域
    } // 结束当前作用域

    /**
     * @brief 创建本地笔记页面
     * @return 无
     * @note 创建本地笔记页面
     */
    void BuildFiles()
    { // 开始处理
        auto *pPage=new QWidget(m_pStack); ///< 容器托管
        auto *pColumn=new QVBoxLayout(pPage); ///< 垂直排列
        auto *pTop=new QHBoxLayout(); ///< 标题行
        m_pFileTitle=new QLabel("本地文件   0",pPage); ///< 初始空目录
        m_pFileTitle->setObjectName("heading"); ///< 强调色
        auto *pRefresh=new QPushButton("刷新",pPage); ///< 手动重扫
        pTop->addWidget(m_pFileTitle,1); ///< 文件数
        pTop->addWidget(pRefresh); ///< 右端按钮
        pColumn->addLayout(pTop); ///< 加入首行
        m_pSearch=new QLineEdit(pPage); ///< 搜索框
        m_pSearch->setObjectName("fileSearch"); ///< 标识
        m_pSearch->setPlaceholderText("筛选文件名"); ///< 搜索提示
        m_pSearch->setClearButtonEnabled(true); ///< 支持快速清空
        pColumn->addWidget(m_pSearch); ///< 搜索栏
        m_pHint=new QLabel("请先选择笔记目录",pPage); ///< 初始提示
        pColumn->addWidget(m_pHint); ///< 辅助信息
        m_pFiles=new QListView(pPage); ///< 虚拟列表
        m_pFiles->setObjectName("fileList"); ///< 测试定位
        m_pFiles->setUniformItemSizes(true); ///< 固定行高避免重复测量
        m_pFiles->setEditTriggers(QAbstractItemView::NoEditTriggers); ///< 禁止修改源文件名
        m_pFiles->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff); ///< 长文件名截断
        m_pNames=new QStringListModel(this); ///< 目录快照
        m_pFilter=new QSortFilterProxyModel(this); ///< 增量筛选
        m_pFilter->setSourceModel(m_pNames); ///< 绑定数据
        m_pFilter->setFilterCaseSensitivity(Qt::CaseInsensitive); ///< 忽略大小写
        m_pFiles->setModel(m_pFilter); ///< 显示过滤结果
        pColumn->addWidget(m_pFiles,1); ///< 列表伸展
        auto *pChoose=new QPushButton("选择文件夹",pPage); ///< 目录入口
        pChoose->setObjectName("primary"); ///< 主操作
        pColumn->addWidget(pChoose); ///< 底部入口
        connect(pChoose,&QPushButton::clicked,this,[this]() ///< 选择目录
        { // 开始处理
            const auto c_strDir=QFileDialog::getExistingDirectory(this,"选择笔记目录",m_strFolder); ///< 系统对话框
            if (!c_strDir.isEmpty()) ///< 已确认
            { // 开始处理
                m_pSearch->clear(); ///< 清除上次筛选
                Browse(c_strDir); ///< 重载目录
                if (m_fnFolder) ///< 允许外部持久化
                { // 开始处理
                    m_fnFolder(c_strDir); ///< 记录路径
                } // 结束当前作用域
            } // 结束当前作用域
        }); // 结束当前作用域
        connect(pRefresh,&QPushButton::clicked,this,[this]() ///< 重新扫描
        { // 开始处理
            Browse(m_strFolder); ///< 保留当前搜索
        }); // 结束当前作用域
        connect(m_pSearch,&QLineEdit::textChanged,this,[this](const QString &_strFilter) ///< 实时搜索
        { // 开始处理
            m_pFilter->setFilterFixedString(_strFilter.trimmed()); ///< 不解释为正则
            CountFiles(); ///< 同步数量
        }); // 结束当前作用域
        connect(m_pSearch,&QLineEdit::returnPressed,this,[this]() ///< 键盘打开
        { // 开始处理
            OpenIndex(m_pFilter->index(0,0)); ///< 打开首个匹配项
        }); // 结束当前作用域
        connect(m_pFiles,&QListView::activated,this,&Sidebar::OpenIndex); ///< 双击或回车
        m_pStack->addWidget(pPage); ///< 共享面板宽度
    } // 结束当前作用域

public: ///< 向主窗口提供导航连接
    std::function<void(const QString&)> m_fnOpen; ///< 打开笔记
    std::function<void(const QString&)> m_fnFolder; ///< 记住目录
    std::function<void()> m_fnSettings; ///< 设置入口
    std::function<void(int)> m_fnSwitch; ///< 切换页面反馈
    QList<QWidget*> notifications;
    void updateIndicators(bool requests,bool messages) {
        notifications[0]->setVisible(requests);
        notifications[1]->setVisible(messages);
    }
    QList<QLabel*> m_lstTitles; ///< 两页统计
    QList<QPushButton*> m_lstOpen; ///< 本机账号入口
    QList<QListWidget*> m_lstContacts; ///< 后续填充好友及会话
    /**
     * @brief 构建四个同宽面板
     * @param [IN] _pOutline 大纲页
     * @param [IN] _pParent 父窗口
     * @return 无
     * @note 构建四个同宽面板
     */
    Sidebar(QWidget *_pOutline,QWidget *_pParent):QWidget(_pParent) ///< 保留主窗口原大纲
    { // 开始处理
        auto *pLayout=new QHBoxLayout(this); ///< 窄导航加固定面板
        pLayout->setContentsMargins(0,0,0,0); ///< 贴边
        pLayout->setSpacing(0); ///< 无额外分隔
        auto *pStrip=new QWidget(this); ///< 图标条
        pStrip->setFixedWidth(52); ///< 按旧版缩放
        auto *pRail=new QVBoxLayout(pStrip); ///< 导航纵列
        pRail->setContentsMargins(5,3,5,5); ///< 边距
        pRail->setSpacing(5); ///< 图标间距
        for (int n=0;n<m_lstNames.size();++n) ///< 四个主入口
        { // 开始处理
            auto *pButton=new QToolButton(pStrip); ///< 点阵按钮
            pButton->setToolTip(m_lstNames[n]); ///< 悬浮提示
            pButton->setAccessibleName(m_lstNames[n]); ///< 辅助功能
            pButton->setFixedSize(42,42); ///< 点击区域
            pButton->setIconSize(QSize(18,18)); ///< 原图大小
            pButton->setCheckable(true); ///< 当前页面高亮
            pButton->setCursor(Qt::PointingHandCursor); ///< 手形
            connect(pButton,&QToolButton::clicked,this,[this,n]() ///< 绑定页序号
            { // 开始处理
                Navigate(n); ///< 按旧版逻辑切换或折叠
            }); // 结束当前作用域
            if (n>=2) {
                auto dot=new QFrame(pButton);
                dot->setAttribute(Qt::WA_TransparentForMouseEvents);
                dot->setFixedSize(9,9);
                dot->setObjectName("notificationDot");
                dot->move(28,5);
                dot->hide();
                notifications.append(dot);
            }
            m_lstTabs.append(pButton); ///< 保存按钮
            pRail->addWidget(pButton); ///< 加入导航
        } // 结束当前作用域
        pRail->addStretch(1); ///< 将设置放到底部
        m_pGear=new QToolButton(pStrip); ///< 设置入口
        m_pGear->setToolTip("设置"); ///< 提示
        m_pGear->setAccessibleName("设置"); ///< 可访问标签
        m_pGear->setCursor(Qt::PointingHandCursor); ///< 可点击
        m_pGear->setFixedSize(42,42); ///< 统一尺寸
        m_pGear->setIconSize(QSize(18,18)); ///< 点阵尺寸
        connect(m_pGear,&QToolButton::clicked,this,[this]() ///< 由主窗口管理对话框
        { // 开始处理
            if (m_fnSettings) ///< 回调存在
            { // 开始处理
                m_fnSettings(); ///< 打开设置
            } // 结束当前作用域
        }); // 结束当前作用域
        pRail->addWidget(m_pGear); ///< 放到最下方
        pLayout->addWidget(pStrip); ///< 左侧图标栏
        m_pStack=new QStackedWidget(this); ///< 仅切换当前页
        m_pStack->setObjectName("sidePages"); ///< 统一样式
        m_pStack->setFixedWidth(221); ///< 维持四页固定等宽
        m_pStack->addWidget(_pOutline); ///< 大纲首页
        BuildFiles(); ///< 本地文件
        for (int n=2;n<4;++n) ///< 好友与消息页面
        { // 开始处理
            auto *pPage=new QWidget(m_pStack); ///< 统一容器
            auto *pColumn=new QVBoxLayout(pPage); ///< 纵向排列
            auto *pHeading=new QLabel(m_lstNames[n]+"   0",pPage); ///< 页面标题
            pHeading->setObjectName("heading"); ///< 标题颜色
            pHeading->setMinimumHeight(35); ///< 统一标题高度
            pColumn->addWidget(pHeading); ///< 顶部标题
            m_lstTitles.append(pHeading); ///< 统计更新
            auto *pOpen=new QPushButton("登录 / 注册",pPage); ///< 本机账号入口
            pOpen->setObjectName("primary"); ///< 主操作
            pColumn->addWidget(pOpen); ///< 置于列表顶部
            m_lstOpen.append(pOpen); ///< 交给账号模块
            auto *pList=new QListWidget(pPage); ///< 数据接入点
            pColumn->addWidget(pList,1); ///< 伸展区域
            m_lstContacts.append(pList); ///< 供账号模块更新
            m_pStack->addWidget(pPage); ///< 添加页面
        } // 结束当前作用域
        pLayout->addWidget(m_pStack); ///< 侧栏占用固定宽度
        setFixedWidth(pStrip->width()+m_pStack->width()); ///< 固定初始宽度
        m_lstTabs.first()->setChecked(true); ///< 选中大纲
        m_lstIcons=ReadText(":/navigation.txt").split('\n',Qt::SkipEmptyParts); ///< 原版导航点阵
    } // 结束当前作用域

    /**
     * @brief 刷新像素图标
     * @param [IN] _objTheme 当前主题
     * @return 无
     * @note 刷新像素图标
     */
    void Recolor(const Theme &_objTheme)
    { // 开始处理
        for (int n=0;n<m_lstTabs.size();++n) ///< 导航图标
        { // 开始处理
            m_lstTabs[n]->setIcon(QIcon(Sprite(m_lstIcons.value(n).trimmed(),_objTheme.m_clrInk,_objTheme.m_clrAccent))); ///< 双主题颜色
        } // 结束当前作用域
        m_pGear->setIcon(QIcon(Sprite(m_lstIcons.value(5).trimmed(),_objTheme.m_clrInk,_objTheme.m_clrAccent))); ///< 齿轮
    } // 结束当前作用域

    void togglePanel() {
        Navigate(m_pStack->currentIndex());
    }

    void setSettingsTip(const QString &text) {
        m_pGear->setToolTip(text);
    }

    /**
     * @brief 切换或折叠侧边栏
     * @param [IN] _nPage 页面序号
     * @return 无
     * @note 切换或折叠侧边栏
     */
    void Navigate(int _nPage)
    { // 开始处理
        if (_nPage<0||_nPage>=m_pStack->count()) ///< 边界检查
        { // 开始处理
            return; ///< 不改变状态
        } // 结束当前作用域
        const bool c_bOpen=m_pStack->isHidden()||_nPage!=m_pStack->currentIndex(); ///< 二次点击折叠
        m_pStack->setCurrentIndex(_nPage); ///< 复用原页面
        setFixedWidth(m_pGear->parentWidget()->width()+(c_bOpen?m_pStack->width():0)); ///< 折叠时立即归还正文宽度
        m_pStack->setVisible(c_bOpen); ///< 只在折叠时调整宽度
        for (int n=0;n<m_lstTabs.size();++n) ///< 更新选中态
        { // 开始处理
            m_lstTabs[n]->setChecked(c_bOpen&&_nPage==n); ///< 单一高亮
        } // 结束当前作用域
        if (m_fnSwitch) ///< 有订阅者
        { // 开始处理
            m_fnSwitch(c_bOpen?_nPage:-1); ///< 折叠传负值
        } // 结束当前作用域
    } // 结束当前作用域

    /**
     * @brief 异步读取指定笔记目录
     * @param [IN] _strFolder 目录绝对路径
     * @return 无
     * @note 异步读取指定笔记目录
     */
    void Browse(const QString &_strFolder)
    { // 开始处理
        const int c_nVersion=++m_nRevision; ///< 区分过期请求
        m_strFolder=_strFolder; ///< 保存路径
        m_pNames->setStringList({}); ///< 禁止误开上一目录
        CountFiles(); ///< 清零
        m_pHint->setToolTip(QDir::toNativeSeparators(_strFolder)); ///< 完整路径
        if (_strFolder.isEmpty()) ///< 尚未选择
        { // 开始处理
            m_pHint->setText("请先选择笔记目录"); ///< 提示
            return; ///< 禁止回落到工作目录
        } // 结束当前作用域
        m_pHint->setText("正在读取目录…"); ///< 后台扫描
        auto *pWatcher=new QFutureWatcher<QPair<bool,QStringList>>(this); ///< 异步结果由控件托管
        connect(pWatcher,&QFutureWatcherBase::finished,this,[this,pWatcher,c_nVersion]() ///< 主线程接收
        { // 开始处理
            auto objResult=pWatcher->result(); ///< 文件列表
            pWatcher->deleteLater(); ///< 安全延迟释放
            if (c_nVersion!=m_nRevision) ///< 选择了其他目录
            { // 开始处理
                return; ///< 丢弃旧结果
            } // 结束当前作用域
            m_pNames->setStringList(objResult.second); ///< 数据源一次更新
            CountFiles(); ///< 重新计数
            m_pHint->setText(objResult.first?(objResult.second.isEmpty()?"目录中没有笔记":"双击打开笔记"):"目录不可用，请重新选择"); ///< 目录结果提示
        }); // 结束当前作用域
        pWatcher->setFuture(QtConcurrent::run([_strFolder]() ///< 后台只接触路径副本
        { // 开始处理
            QDir objDir(_strFolder); ///< 当前目录
            const QStringList c_lstTypes={"*.md","*.markdown","*.txt"}; ///< 与旧版相同
            return qMakePair(objDir.exists()&&objDir.isReadable(),objDir.entryList(c_lstTypes,QDir::Files|QDir::Readable,QDir::Name|QDir::IgnoreCase)); ///< 不递归
        })); // 结束当前作用域
    } // 结束当前作用域
}; // 结束当前作用域
#endif // _PINENOTE_SIDEBAR_H_
