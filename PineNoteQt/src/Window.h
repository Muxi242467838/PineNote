/**
 * Copyright (c) 2026 zaxen
 * @file Window.h
 * @brief 编辑器主窗口、偏好联动、文件保护与大纲导航
 * @author zaxen
 * @date 2026-12-26
 * @version 开发中
 * @note 编辑器主窗口、偏好联动、文件保护与大纲导航
 */
#ifndef _PINENOTE_WINDOW_H_ // 防止重复包含
#define _PINENOTE_WINDOW_H_ ///< 头文件保护
#include "NoteExport.h"
#include "Chrome.h"
#include "OutlineIndex.h"
#include "NoteReader.h"
#include "Paper.h" // 引入"Paper.h"接口
#include "Sidebar.h" // 引入"Sidebar.h"接口
#include "Formatting.h" // 引入"Formatting.h"接口
#include "SocialPanel.h" // 引入"SocialPanel.h"接口

class PaperArea : public QWidget ///< 编辑区边距容器
{ // 开始处理
    int m_nMargin=32; ///< 用户期望值
public: ///< 页面由主窗体持有
    /**
     * @brief 创建编辑承载区域
     * @param [IN] _pPaper 正文控件
     * @param [IN] _pParent 父窗口
     * @return 无
     * @note 创建编辑承载区域
     */
    PaperArea(Paper *_pPaper,QWidget *_pParent):QWidget(_pParent) ///< 容器统一计算宽度
    { // 开始处理
        auto *pBox=new QVBoxLayout(this); ///< 垂直布局
        pBox->setSizeConstraint(QLayout::SetNoConstraint); ///< 避免大边距阻止窗口缩小
        pBox->addWidget(_pPaper); ///< 自动拥有编辑器
        setMinimumWidth(220); ///< 保证基本可读区域
        SetMargin(m_nMargin); ///< 初始化
    } // 结束当前作用域
    /**
     * @brief 安全应用水平页边距
     * @param [IN] _nPixels 每侧像素
     * @return 无
     * @note 安全应用水平页边距
     */
    void SetMargin(int _nPixels)
    { // 开始处理
        m_nMargin=qBound(0,_nPixels,500); ///< 保护用户数值
        int nInset=qMin(m_nMargin,qMax(0,(width()-240)/2)); ///< 预留正文与滚动条
        layout()->setContentsMargins(0,0,0,0);
        static_cast<Paper*>(layout()->itemAt(0)->widget())->setPageInset(nInset);
    } // 结束当前作用域
    /**
     * @brief 调整窗口后重新计算留白
     * @param [IN,OUT] _pEvent 尺寸事件
     * @return 无
     * @note 调整窗口后重新计算留白
     */
    void resizeEvent(QResizeEvent *_pEvent) override
    { // 开始处理
        QWidget::resizeEvent(_pEvent); ///< 使用基类布局
        SetMargin(m_nMargin); ///< 窄窗自动缩小
    } // 结束当前作用域
}; // 结束当前作用域

class ToolStrip : public QToolBar ///< 原版分组工具栏
{ // 开始处理
    const Theme &m_objColors; ///< 主窗口共享色板
public: ///< 由主窗体托管
    /**
     * @brief 创建点阵工具栏
     * @param [IN] _objColors 主题
     * @param [IN] _pParent 主窗口
     * @return 无
     * @note 创建点阵工具栏
     */
    ToolStrip(const Theme &_objColors,QMainWindow *_pParent):QToolBar("编辑",_pParent),m_objColors(_objColors) ///< 按原版高度布局
    { // 开始处理
        setFixedHeight(56); ///< 工具行及上下留白
    } // 结束当前作用域
    /**
     * @brief 沿可见动作边界绘制底板
     * @param [IN,OUT] _pEvent 重绘区域
     * @return 无
     * @note 沿可见动作边界绘制底板
     */
    void paintEvent(QPaintEvent *_pEvent) override
    { // 开始处理
        QToolBar::paintEvent(_pEvent); ///< 保留原生溢出菜单
        QPainter objPen(this); ///< 先绘底板再由子控件绘制图标
        objPen.setRenderHint(QPainter::Antialiasing); ///< 平滑圆角
        objPen.setPen(Qt::NoPen); ///< 隐藏描边
        objPen.setBrush(m_objColors.m_clrPanel); ///< 当前主题背景
        QRect rcGroup; ///< 收集一组可见按钮
        for (auto *pAction:actions()) ///< 按显示顺序遍历
        { // 开始处理
            auto *pItem=widgetForAction(pAction); ///< 取得实际布局
            if (pItem&&pItem->isVisible()&&qobject_cast<QToolButton*>(pItem)&&!pAction->isSeparator()) ///< 仅普通动作
            { // 开始处理
                rcGroup=rcGroup.united(pItem->geometry()); ///< 合并相邻按钮
            } // 结束当前作用域
            else if (!rcGroup.isEmpty()) ///< 分隔符或弹性区收尾
            { // 开始处理
                objPen.drawRoundedRect(rcGroup.adjusted(-3,-3,3,3),11,11); ///< 复用原版外扩与圆角
                rcGroup=QRect(); ///< 清空当前分组
            } // 结束当前作用域
        } // 结束当前作用域
        if (!rcGroup.isEmpty()) ///< 末组没有分隔符
        { // 开始处理
            objPen.drawRoundedRect(rcGroup.adjusted(-3,-3,3,3),11,11); ///< 绘制尾组
        } // 结束当前作用域
    } // 结束当前作用域
}; // 结束当前作用域

class Window : public QMainWindow ///< 主窗口统一管理笔记和视图
{ // 开始处理
    Preferences m_objPrefs=Preferences::Load(); ///< 独立偏好设置
    Sidebar *m_pSidebar=nullptr; ///< 导航面板
    PaperArea *m_pArea=nullptr; ///< 两侧留白
    OutlineIndex outline;
    bool resetFolds=true;
    bool m_bDirtyOutline=true; ///< 结构变化时重建
    bool m_bAutomatic=false; ///< 是否由大文件规则进入轻量模式
    Theme m_objTheme; ///< 当前主题
    Paper *m_pPaper=nullptr; ///< 中央编辑器
    QTreeWidget *m_pOutline=nullptr; ///< 层级大纲
    QLabel *m_pSummary=nullptr; ///< 状态栏文本
    QLabel *m_pCaption=nullptr; ///< 大纲统计
    QToolBar *m_pTools=nullptr; ///< 顶部工具栏
    QComboBox *m_pThemes=nullptr; ///< 主题选择
    QTimer m_objDelay; ///< 合并大纲刷新
    QMap<QString,QAction*> m_mapActions; ///< 动作和图标对应关系
    QString m_strFile; ///< 当前路径
    QByteArray m_bufDisk; ///< 外部修改检查
    bool m_bBom=false; ///< 文件编码标志
    bool m_bCrLf=true; ///< 保留换行类型
    bool m_bPlain=false; ///< 源码模式
    QFutureWatcher<NoteReadResult> *opening=nullptr;
    QShortcut *stopOpening=nullptr;
    QString loadStatus;
    SocialPanel *social=nullptr;

    /**
     * @brief 创建图标按钮
     * @param [IN] _strName 命令名称
     * @param [IN] _objKey 快捷键
     * @param [IN] _fnRun 处理函数
     * @return 动作指针由工具栏托管
     * @note 创建图标按钮
     */
    QAction *Action(const QString &_strName,const QKeySequence &_objKey,const std::function<void()> &_fnRun)
    { // 开始处理
        auto *pAction=m_pTools->addAction(_strName); ///< 创建动作
        pAction->setShortcut(_objKey); ///< 绑定快捷键
        pAction->setToolTip(_strName+" "+_objKey.toString(QKeySequence::NativeText)); ///< 提示文字
        connect(pAction,&QAction::triggered,this,_fnRun); ///< 自动断开
        m_mapActions.insert(_strName,pAction); ///< 缓存用于主题切换
        return pAction; ///< 支持选中状态
    } // 结束当前作用域

    /**
     * @brief 为选择范围包裹 Markdown 标记
     * @param [IN] _strLeft 前缀
     * @param [IN] _strRight 后缀
     * @return 无
     * @note 为选择范围包裹 Markdown 标记
     */
    void Wrap(const QString &_strLeft,const QString &_strRight)
    { // 开始处理
        if (m_pPaper->m_bComposing||m_pPaper->m_pLanguage) {
            return;
        }
        ToggleFormat(*m_pPaper,_strLeft,_strRight);
        syncFormatButtons(); ///< 六种格式统一开关
    } // 结束当前作用域

    void exportNote(bool picture) {
        m_pPaper->FinishLanguage(true);
        if (m_pPaper->m_bComposing) {
            QGuiApplication::inputMethod()->commit();
        }
        const bool clipboardOnly=picture&&m_objPrefs.m_bClipboard;
        QString target;
        if (!clipboardOnly) {
            QFileDialog dialog(this,"导出笔记");
            dialog.setAcceptMode(QFileDialog::AcceptSave);
            auto filters=picture?QStringList{"PNG 图片 (*.png)","JPEG 图片 (*.jpg *.jpeg)"}:
                                 QStringList{"PDF 文档 (*.pdf)","Word 文档 (*.docx)"};
            dialog.setNameFilters(filters);
            dialog.setDefaultSuffix(picture?"png":"pdf");
            connect(&dialog,&QFileDialog::filterSelected,&dialog,[&dialog](const QString &filter) {
                dialog.setDefaultSuffix(filter.section("*.",1,1).section(' ',0,0).remove(')'));
            });
            if (!m_strFile.isEmpty()) {
                dialog.setDirectory(QFileInfo(m_strFile).absolutePath());
            }
            dialog.selectFile(m_strFile.isEmpty()?"未命名":QFileInfo(m_strFile).completeBaseName());
            if (!dialog.exec()||dialog.selectedFiles().isEmpty()) {
                return;
            }
            target=dialog.selectedFiles().first();
            const QFileInfo info(target);
            const QStringList allowed=picture?QStringList{"png","jpg","jpeg"}:QStringList{"pdf","docx"};
            if (!allowed.contains(info.suffix().toLower())||(!m_strFile.isEmpty()&&info==QFileInfo(m_strFile))) {
                QMessageBox::warning(this,"导出笔记","请选择对应的格式，并使用不同于原笔记的文件名。");
                return;
            }
        }
        QString error;
        QApplication::setOverrideCursor(Qt::WaitCursor);
        NoteExport renderer(m_objTheme,*m_pPaper);
        if (clipboardOnly) {
            const auto image=renderer.picture(error);
            if (!image.isNull()) {
                QApplication::clipboard()->setImage(image);
            }
        } else {
            renderer.write(target,error);
        }
        QApplication::restoreOverrideCursor();
        if (!error.isEmpty()) {
            QMessageBox::warning(this,"无法导出笔记",error);
        } else {
            statusBar()->showMessage(clipboardOnly?"长图已复制到剪贴板":"已导出  "+QFileInfo(target).fileName(),4000);
        }
        m_pPaper->setFocus();
    }

    int activeHeading=-1;
    int formatStart=-1;
    int formatEnd=-1;
    void showHeading(int level) {
        m_mapActions.value("标题")->setChecked(level!=0);
        if (level==activeHeading) {
            return;
        }
        activeHeading=level;
        auto action=m_mapActions.value("标题");

        action->setToolTip(level?QString("取消 %1 级标题，点击箭头切换级别").arg(level):"设为二级标题，点击箭头选择级别");
        for (auto entry:action->menu()->actions()) {
            if (entry->isCheckable()) {
                entry->setChecked(entry->data().toInt()==level);
            }
        }
        // 右下角的数字与当前标题级别一致，未选中时指示默认操作。
        static const QStringList digits={".+.++..+..+.+++","+++..+++++..+++","+++..++++..++++","+.++.++++..+..+","++++..+++..++++","++++..++++.++++"};
        const auto number=digits.value(level?level-1:1);
        auto rows=m_objTheme.m_mapSprites.value("标题").split('/');
        if (rows.size()>=9) {
            for (int y=0;y<5;++y) {
                rows[4+y]=rows[4+y].left(8)+number.mid(y*3,3);
            }
            action->setIcon(QIcon(new PixelIcon(rows.join('/'),m_objTheme.m_clrInk,m_objTheme.m_clrAccent)));
        }
    }
    void syncFormatButtons() {
        if (m_pPaper->m_bComposing||m_mapActions.size()<10) {
            return;
        }
        const auto cursor=m_pPaper->textCursor();
        const int start=cursor.selectionStart();
        auto block=m_pPaper->document()->findBlock(start);
        if (!block.isValid()) {
            return;
        }
        formatStart=start;
        formatEnd=cursor.selectionEnd();
        if (auto table=m_mapActions.value("表格")) {
            table->setChecked(TableEditing::row(block)!=nullptr);
        }
        if (block.length()>4097) {
            showHeading(0);
            for (const QString &name:QStringList{"标题","引用","加粗","斜体","行内代码","代码块"}) {
                m_mapActions.value(name)->setChecked(name=="代码块"&&block.userState()>0);
            }
            return;
        }
        const QString text=block.text();
        const int first=start-block.position();
        const int last=cursor.selectionEnd()-block.position();
        const bool fenced=!m_bPlain&&(block.userState()>0||block.previous().userState()>0);
        const auto prefix=QStringView(text).left(12).trimmed();
        static const QRegularExpression heading("^ {0,3}(#{1,6})(?:\\s|$)");
        showHeading(!fenced&&prefix.startsWith('#')?int(heading.match(text.left(12)).captured(1).size()):0);
        m_mapActions.value("引用")->setChecked(!fenced&&prefix.startsWith('>'));
        m_mapActions.value("代码块")->setChecked(fenced);
        bool bold=false,italic=false,code=false;
        if (!fenced&&last<=text.size()&&mayHaveInlineMarkup(text)) {
            const QStringView source(text);
            const auto surrounded=[&](const QString &mark) {
                return first>=mark.size()&&source.sliced(first-mark.size(),mark.size())==mark
                    &&source.mid(last,mark.size())==mark;
            };
            const QString tick(QChar(96));
            bold=surrounded("**");
            italic=surrounded("*")&&(!bold||surrounded("***"));
            code=surrounded(tick);
            if (!code&&!bold&&!italic) {
                const auto marker=m_pPaper->m_pSyntax->markerAt(block,text,first,last);
                code=marker.startsWith(tick);
                bold=isStrong(marker);
                italic=isEmphasis(marker);
            }
        }
        m_mapActions.value("加粗")->setChecked(bold);
        m_mapActions.value("斜体")->setChecked(italic);
        m_mapActions.value("行内代码")->setChecked(code);
    }

    void BindKeys() {
        const auto &items=editorShortcuts();
        for (int i=0;i<items.size();++i) {
            const auto &item=items.at(i);
            auto action=m_mapActions.value(item.name);
            if (!action) {
                continue;
            }
            // 排版键只对正文有效，聊天、搜索和语言输入框保留各自的按键。
            QWidget *target=item.editorOnly?static_cast<QWidget*>(m_pPaper):static_cast<QWidget*>(this);
            if (!target->actions().contains(action)) {
                target->addAction(action);
            }
            action->setShortcutContext(item.editorOnly?Qt::WidgetShortcut:Qt::WindowShortcut);
            action->setShortcut(QKeySequence::fromString(m_objPrefs.m_lstKeys[i],QKeySequence::PortableText));
            action->setAutoRepeat(false);
            const auto key=action->shortcut().toString(QKeySequence::NativeText);
            auto tip=item.name;
            if (!key.isEmpty()) {
                tip+="   "+key;
            }
            if (item.name=="表格") {
                tip+="\n插入 3 列 3 行，或将选中的制表符文本转换成表格\n"+TableEditing::shortcutHelp();
            } else if (item.name=="导出长图") {
                tip+="\nPNG / JPEG";
            }
            action->setToolTip(tip);
        }
        m_pSidebar->setSettingsTip(m_mapActions.value("设置")->toolTip()+"\n"+m_mapActions.value("快捷键")->toolTip());
    }

    void setupEditingActions(QMenu *headings) {
        auto command=[this](const QString &name,QMenu *menu,const std::function<void()> &fn) {
            auto action=menu?menu->addAction(name):new QAction(name,this);
            m_mapActions.insert(name,action);
            connect(action,&QAction::triggered,this,fn);
            return action;
        };
        auto split=[this](QAction *action,QMenu *menu) {
            action->setMenu(menu);
            if (auto button=qobject_cast<QToolButton*>(m_pTools->widgetForAction(action))) {
                button->setObjectName("splitButton");
                button->setPopupMode(QToolButton::MenuButtonPopup);
            }
        };
        headings->addSeparator();
        auto paragraph=command("正文",headings,[this] {
            formatRows(*m_pPaper,{});
            syncFormatButtons();
        });
        paragraph->setCheckable(true);
        paragraph->setData(0);
        for (int direction:{1,-1}) {
            command(direction>0?"加深一级":"减浅一级",headings,[this,direction] {
                formatRows(*m_pPaper,{},direction);
                syncFormatButtons();
            });
        }
        auto more=new QMenu(m_pTools);
        command("有序列表",more,[this] { Wrap("1. ",{}); });
        command("无序列表",more,[this] { Wrap("- ",{}); });
        command("任务列表",more,[this] { Wrap("- [ ] ",{}); });
        more->addSeparator();
        command("删除线",more,[this] { Wrap("~~","~~"); });
        command("插入链接",more,[this] { insertMarkdownLink(*m_pPaper); });
        split(m_mapActions.value("引用"),more);
        auto insert=[this](int columns,int rows) {
            const auto hint=TableEditing::insert(*m_pPaper,columns,rows);
            if (!hint.isEmpty()) {
                statusBar()->showMessage(hint,4000);
            }
            syncFormatButtons();
        };
        auto table=Action("表格",{},[insert] { insert(3,3); });
        table->setCheckable(true);
        auto sizes=new QMenu(m_pTools);
        for (int width:{2,3,4,5}) {
            auto option=sizes->addAction(QString("%1 列 × 3 行").arg(width));
            connect(option,&QAction::triggered,this,[insert,width] { insert(width,3); });
        }
        split(table,sizes);
        command("切换侧栏",nullptr,[this] { m_pSidebar->togglePanel(); });
        command("设置",nullptr,[this] { Settings(); });
        command("快捷键",nullptr,[this] { Settings(true); });
    }

    /**
     * @brief 打开设置并提交有效草稿
     * @return 无
     * @note 打开设置并提交有效草稿
     */
    void Settings(bool keyboard=false)
    { // 开始处理
        m_pPaper->commitPendingInput();
        const auto previous=m_objPrefs;
        {
            OptionsDialog dialog(m_objPrefs,m_objTheme,this);
            if (keyboard) {
                dialog.showShortcuts();
            }
            if (dialog.exec()!=QDialog::Accepted) {
                return;
            }
            m_objPrefs=dialog.Result();
        }
        // 先销毁设置窗口，避免全局换肤再为刚才的预览和键位控件排版。
        if (previous.m_bRemember!=m_objPrefs.m_bRemember||previous.m_bPresence!=m_objPrefs.m_bPresence||
            previous.m_bAlerts!=m_objPrefs.m_bAlerts) {
            social->settingsChanged(previous);
        }
        const QSignalBlocker c_objLock(m_pThemes); ///< 避免重复调用主题切换
        m_pThemes->setCurrentIndex(m_objPrefs.m_nTheme); ///< 同步主题控件
        const bool previousPlain=m_bPlain;
        const bool marginChanged=previous.m_nMargin!=m_objPrefs.m_nMargin;
        if (m_bAutomatic&&previous.m_bFast!=m_objPrefs.m_bFast) ///< 已按规则进入源码模式
        { // 开始处理
            m_bPlain=m_objPrefs.m_bFast; ///< 随偏好切换
            m_mapActions.value("源码 / 高亮")->setChecked(m_bPlain); ///< 更新工具栏
        } // 结束当前作用域
        if (previous.m_lstKeys!=m_objPrefs.m_lstKeys) {
            BindKeys();
        }
        // 非外观设置不触发全局换肤或全文高亮。
        const bool themeChanged=previous.m_nTheme!=m_objPrefs.m_nTheme;
        const bool textChanged=previousPlain!=m_bPlain||previous.m_bLiteral!=m_objPrefs.m_bLiteral||
            previous.faces!=m_objPrefs.faces||previous.sizes.mid(0,8)!=m_objPrefs.sizes.mid(0,8);
        const bool spacingChanged=previous.sizes[8]!=m_objPrefs.sizes[8];
        const bool batch=themeChanged||spacingChanged||marginChanged;
        if (batch||textChanged) {
            auto apply=[&] {
                if (marginChanged) {
                    m_pArea->SetMargin(m_objPrefs.m_nMargin);
                }
                m_pPaper->m_pSyntax->sizes=m_objPrefs.sizes;
                m_pPaper->m_pSyntax->faces=m_objPrefs.faces;
                if (themeChanged) {
                    ApplyTheme(m_objPrefs.m_nTheme);
                } else if (textChanged) {
                    m_pPaper->Mode(m_bPlain,m_objPrefs.m_bLiteral);
                    if (!previousPlain||!m_bPlain) {
                        syncFormatButtons();
                        m_objDelay.start();
                    }
                }
                if (spacingChanged) {
                    m_pPaper->applyLeading();
                }
            };
            if (batch) {
                m_pPaper->relayout(apply);
            } else {
                // 单独修改字体时，由编辑器按当前显示模式决定是否需要重排。
                apply();
            }
        }
        m_pPaper->setFocus();
    } // 结束当前作用域

    /**
     * @brief 定位光标对应的可见大纲行
     * @return 无
     * @note 定位光标对应的可见大纲行
     */
    void FollowHeading()
    { // 开始处理
        if (m_bDirtyOutline||m_pPaper->m_bComposing||!m_pOutline->isVisible()) ///< 正在变更结构
        { // 开始处理
            return; ///< 刷新后再定位
        } // 结束当前作用域
        auto pItem=outline.nearest(m_pPaper->textCursor().blockNumber());
        if (!pItem) {
            m_pOutline->setCurrentItem(nullptr);
            return;
        }
        for (auto *pParent=pItem->parent();pParent!=nullptr;pParent=pParent->parent()) ///< 向上检查折叠
        { // 开始处理
            if (!pParent->isExpanded()) ///< 祖先折叠
            { // 开始处理
                pItem=pParent; ///< 映射到可见节点
            } // 结束当前作用域
        } // 结束当前作用域
        if (m_pOutline->currentItem()!=pItem) ///< 只在切换章节时更新
        { // 开始处理
            m_pOutline->setCurrentItem(pItem); ///< 高亮大纲
        } // 结束当前作用域
    } // 结束当前作用域

    /**
     * @brief 应用指定配色
     * @param [IN] _nIndex 主题序号
     * @return 无
     * @note 应用指定配色
     */
    void ApplyTheme(int _nIndex)
    { // 开始处理
        m_pPaper->m_pSyntax->sizes=m_objPrefs.sizes;
        m_pPaper->m_pSyntax->faces=m_objPrefs.faces;
        m_objTheme.Apply(_nIndex); ///< 重新配色
        m_pSidebar->Recolor(m_objTheme);
        if (auto account=m_pTools->findChild<QPushButton*>("account")) {
            const auto person="...###.../..#+++#../..#+++#../...###.../........./..#####../.#+++++#./#+++++++#/#.......#";
            account->setIcon(QIcon(new PixelIcon(person,m_objTheme.m_clrAccent,m_objTheme.m_clrMuted)));
            account->setIconSize(QSize(18,18));
        } ///< 切换色板
        for (auto it=m_mapActions.cbegin();it!=m_mapActions.cend();++it) ///< 同步像素按钮
        { // 开始处理
            if (m_objTheme.m_mapSprites.contains(it.key())) {
                it.value()->setIcon(QIcon(new PixelIcon(m_objTheme.m_mapSprites.value(it.key()),m_objTheme.m_clrInk,m_objTheme.m_clrAccent)));
            }
        } // 结束当前作用域
        m_pPaper->Mode(m_bPlain,m_objPrefs.m_bLiteral); ///< 重新着色
        activeHeading=-1;
        syncFormatButtons();
        m_objDelay.start(); ///< 刷新状态
    } // 结束当前作用域

    /**
     * @brief 更新标题、字数和文档树
     * @return 无
     * @note 更新标题、字数和文档树
     */
    void Refresh()
    { // 开始处理
        if (m_pPaper->m_bComposing) ///< 等待拼音提交
        { // 开始处理
            m_objDelay.start(); ///< 延后处理
            return; ///< 不读取输入中的光标或文本
        } // 结束当前作用域
        QTextDocument *pDoc=m_pPaper->document(); ///< 当前文档
        const QString c_strTitle=m_strFile.isEmpty()?"未命名.md":QFileInfo(m_strFile).fileName(); ///< 显示文件名
        setWindowTitle((pDoc->isModified()?QString("● "):QString())+c_strTitle+"  —  PineNote"); ///< 未保存标识
        m_pSummary->setText(QString("%1      %2      %3 字符      UTF-8    ").arg(pDoc->isModified()?"未保存":m_strFile.isEmpty()?"本地编辑":"已保存").arg(m_bPlain?(m_bAutomatic?"轻量源码":"源码"):"Markdown").arg(pDoc->characterCount()-1)); ///< 显示输入反馈
        if (!m_bDirtyOutline||!m_pOutline->isVisible()) ///< 侧栏关闭
        { // 开始处理
            return; ///< 避免无用遍历
        } // 结束当前作用域

        int fenceState=0;
        QSet<QPair<QString,int>> folded;
        QHash<QString,int> occurrences;
        if (!resetFolds) {
            for (QTreeWidgetItemIterator it(m_pOutline);*it;++it) {
                const QString key=(*it)->text(0);
                const int index=occurrences[key]++;
                if (!(*it)->isExpanded()&&(*it)->childCount()) {
                    folded.insert({key,index});
                }
            }
            occurrences.clear();
        }
        resetFolds=false;
        const int c_nScroll=m_pOutline->verticalScrollBar()->value(); ///< 保留滚动位置
        m_pOutline->setUpdatesEnabled(false); ///< 合并视图刷新
        outline.reset(pDoc->blockCount());
        m_pOutline->clear(); ///< 清除旧索引
        QList<QTreeWidgetItem*> lstParents{m_pOutline->invisibleRootItem()}; ///< 层级栈
        int nCount=0; ///< 标题数量
        for (auto objBlock=pDoc->begin();objBlock.isValid();objBlock=objBlock.next()) ///< 顺序扫描
        { // 开始处理
            if (!OutlineIndex::possibleMarker(objBlock)) {
                continue;
            }
            const auto c_strLine=objBlock.text();
            if (OutlineIndex::isMarker(c_strLine)) ///< 下一次删除标记也需更新
            { // 开始处理
                outline.addMarker(objBlock.blockNumber()); ///< 保存结构候选行
            } // 结束当前作用域
            if (fenceState) {
                if (CodeFence::closing(c_strLine,fenceState)) {
                    fenceState=0;
                }
                continue;
            }
            fenceState=CodeFence::opening(c_strLine);
            const auto c_objTitle=OutlineIndex::titlePattern().match(c_strLine); ///< 获取层级
            if (!c_objTitle.hasMatch()) ///< 普通行
            { // 开始处理
                continue; ///< 跳过
            } // 结束当前作用域
            const int c_nDepth=c_objTitle.capturedLength(1); ///< 真实标题深度
            while (lstParents.size()>1&&lstParents.last()->data(0,Qt::UserRole+1).toInt()>=c_nDepth) ///< 回到对应父节点
            { // 开始处理
                lstParents.removeLast(); ///< 出栈
            } // 结束当前作用域
            auto *pItem=new QTreeWidgetItem(lstParents.last(),{c_objTitle.captured(2).trimmed()}); ///< 树拥有节点
            pItem->setData(0,Qt::UserRole+1,c_nDepth);
            outline.addHeading(objBlock.blockNumber(),pItem);
            pItem->setData(0,Qt::UserRole+2,c_objTitle.capturedStart(2)); ///< 标题内容相对偏移
            pItem->setExpanded(folded.isEmpty()||!folded.contains({pItem->text(0),occurrences[pItem->text(0)]++})); ///< 恢复折叠
            lstParents.append(pItem); ///< 作为后续父节点
            ++nCount; ///< 标题计数
        } // 结束当前作用域
        m_pCaption->setText(QString("   文档大纲    %1").arg(nCount)); ///< 同步标题
        m_pOutline->verticalScrollBar()->setValue(c_nScroll); ///< 还原滚动
        m_bDirtyOutline=false; ///< 索引就绪
        FollowHeading(); ///< 定位当前段落
        m_pOutline->setUpdatesEnabled(true); ///< 提交绘制
    } // 结束当前作用域

    /**
     * @brief 初始化笔记和文件状态
     * @param [IN] _strPath 文件位置
     * @param [IN] note 原始字节及已解码的正文
     * @return 无
     * @note 初始化笔记和文件状态
     */
    void Load(const QString &_strPath,const NoteReadResult &note)
    { // 开始处理
        m_strFile=_strPath; ///< 记录路径
        m_bufDisk=note.bytes; ///< 保留原始字节
        m_bBom=note.bytes.startsWith("\xef\xbb\xbf"); ///< UTF-8 签名
        m_bCrLf=_strPath.isEmpty()||note.crlf; ///< 保存时沿用
        m_pPaper->m_pSyntax->m_strRoot=QFileInfo(_strPath).absolutePath(); ///< 图片相对路径
        m_pPaper->m_pSyntax->m_objImages.clear(); ///< 释放上一份缓存
        m_bAutomatic=note.large;
        m_bPlain=m_objPrefs.m_bFast&&m_bAutomatic; ///< 服从偏好设置
        resetFolds=true;
        m_bDirtyOutline=true; ///< 更换文档使原索引失效
        m_mapActions.value("源码 / 高亮")->setChecked(m_bPlain); ///< 同步开关
        m_pPaper->m_pSyntax->m_bPlain=m_bPlain; ///< 避免首次载入长文时排版
        m_pPaper->loadNote(note.text,m_bPlain,m_objPrefs.m_bLiteral);
        m_pPaper->document()->setModified(false);
        syncFormatButtons();
        m_pPaper->setFocus(); ///< 允许输入
        Refresh(); ///< 同步文件信息
    } // 结束当前作用域

    /**
     * @brief 安全保存当前笔记
     * @param [IN] _bAs 是否另存为
     * @return 是否成功
     * @note 安全保存当前笔记
     */
    bool Save(bool _bAs)
    { // 开始处理
        cancelOpen();
        m_pPaper->commitPendingInput();
        QString strPath=m_strFile; ///< 原路径
        if (_bAs||strPath.isEmpty()) ///< 首次保存或另存为
        { // 开始处理
            strPath=QFileDialog::getSaveFileName(this,"另存为",strPath.isEmpty()?"未命名.md":strPath,"Markdown (*.md);;文本文件 (*.txt)"); ///< 使用系统对话框
        } // 结束当前作用域
        if (strPath.isEmpty()) ///< 用户取消
        { // 开始处理
            return false; ///< 不写入
        } // 结束当前作用域
        if (strPath.compare(m_strFile,Qt::CaseInsensitive)==0) ///< 防止覆盖外部编辑
        { // 开始处理
            QFile objFile(strPath); ///< 仅打开原路径
            if (!objFile.open(QIODevice::ReadOnly)||objFile.readAll()!=m_bufDisk) ///< 已移动或修改
            { // 开始处理
                QMessageBox::warning(this,"PineNote","原文件已被外部修改或移动，请另存为其他文件。"); ///< 提醒冲突
                return false; ///< 保留内存正文
            } // 结束当前作用域
        } // 结束当前作用域
        QByteArray bufData=m_bufDisk; ///< 未改动时逐字节保留
        if (m_pPaper->document()->isModified()) ///< 重新编码
        { // 开始处理
            QString strText=m_pPaper->document()->toRawText().replace(QChar::ParagraphSeparator,'\n'); ///< 不写入富文本样式
            if (m_bCrLf) ///< 恢复换行
            { // 开始处理
                strText.replace("\n","\r\n"); ///< Windows 换行
            } // 结束当前作用域
            bufData=strText.toUtf8(); ///< 转换编码
            if (m_bBom) ///< 保留签名
            { // 开始处理
                bufData.prepend("\xef\xbb\xbf"); ///< UTF-8 BOM
            } // 结束当前作用域
        } // 结束当前作用域
        QSaveFile objSave(strPath); ///< 临时文件原子提交
        if (!objSave.open(QIODevice::WriteOnly)||objSave.write(bufData)!=bufData.size()||!objSave.commit()) ///< 检查整次写入
        { // 开始处理
            QMessageBox::warning(this,"保存失败",objSave.errorString()); ///< 反馈失败
            return false; ///< 保留未保存状态
        } // 结束当前作用域
        m_strFile=strPath; ///< 记录新路径
        m_bufDisk=bufData; ///< 同步外部文件基准
        m_pPaper->document()->setModified(false); ///< 更新脏状态
        m_pPaper->m_pSyntax->m_strRoot=QFileInfo(strPath).absolutePath(); ///< 图片目录
        Refresh(); ///< 更新标题
        return true; ///< 文件已落盘
    } // 结束当前作用域

    /**
     * @brief 确认离开当前笔记
     * @return 是否允许关闭
     * @note 确认离开当前笔记
     */
    bool Leave()
    { // 开始处理
        m_pPaper->commitPendingInput();
        if (!m_pPaper->document()->isModified()) ///< 没有未保存的内容
        { // 开始处理
            return true; ///< 安全离开
        } // 结束当前作用域
        auto eAnswer=QMessageBox::question(this,"PineNote","保存当前文档的修改吗？",QMessageBox::Save|QMessageBox::Discard|QMessageBox::Cancel); ///< 确认
        return eAnswer==QMessageBox::Discard||(eAnswer==QMessageBox::Save&&Save(false)); ///< 取消或失败阻止离开
    } // 结束当前作用域

    /**
     * @brief 关闭前保护未保存的正文
     * @param [IN,OUT] _pEvent 关闭请求
     * @return 无
     * @note 关闭前保护未保存的正文
     */
    void closeEvent(QCloseEvent *_pEvent) override
    { // 开始处理
        cancelOpen();
        if (social&&!social->flush()) {
            QMessageBox::warning(this,"PineNote","经验尚未保存，请检查磁盘空间后重试。");
            _pEvent->ignore();
            return;
        }
        if (Leave()) ///< 已确认
        { // 开始处理
            _pEvent->accept(); ///< 关闭
        } // 结束当前作用域
        else ///< 用户取消
        { // 开始处理
            _pEvent->ignore(); ///< 保留
        } // 结束当前作用域
    } // 结束当前作用域

public: ///< 对外接口
    /**
     * @brief 打开本机文件
     * @param [IN] _strPath 绝对路径
     * @return 无
     * @note 打开本机文件
     */
    bool isOpening() const {
        return opening!=nullptr;
    }

    void cancelOpen() {
        if (opening) {
            auto previous=std::exchange(opening,nullptr);
            previous->cancel();
            stopOpening->setEnabled(false);
            if (!loadStatus.isEmpty()&&statusBar()->currentMessage()==loadStatus) {
                statusBar()->clearMessage();
            }
            loadStatus.clear();
        }
    }

    void Open(const QString &path) {
        cancelOpen();
        if (path.isEmpty()||!Leave()) {
            return;
        }
        const auto fullPath=QFileInfo(path).absoluteFilePath();
        auto watcher=new QFutureWatcher<NoteReadResult>(this);
        opening=watcher;
        stopOpening->setEnabled(true);
        const bool alreadyModified=m_pPaper->document()->isModified();
        auto progress=[this,watcher,fullPath]() {
            if (watcher!=opening) {
                return;
            }
            const auto name=fontMetrics().elidedText(QFileInfo(fullPath).fileName(),Qt::ElideMiddle,200);
            loadStatus=QString("正在打开 %1   %2%    ·    Esc 取消").arg(name).arg(watcher->progressValue());
            statusBar()->showMessage(loadStatus);
        };
        // 小文件直接显示结果，避免状态栏短暂闪动。
        QTimer::singleShot(140,watcher,[this,watcher,progress]() {
            progress();
            connect(watcher,&QFutureWatcherBase::progressValueChanged,this,progress);
        });
        connect(watcher,&QFutureWatcherBase::finished,this,[this,watcher,fullPath,alreadyModified]() {
            watcher->deleteLater();
            if (opening!=watcher) {
                return;
            }
            opening=nullptr;
            stopOpening->setEnabled(false);
            if (!loadStatus.isEmpty()&&statusBar()->currentMessage()==loadStatus) {
                statusBar()->clearMessage();
            }
            loadStatus.clear();
            if (watcher->isCanceled()) {
                return;
            }
            // 读取期间用户继续写作时保留新内容，绝不把迟到的结果套在当前文档上。
            if (m_pPaper->m_bComposing||m_pPaper->m_pLanguage||
                (!alreadyModified&&m_pPaper->document()->isModified())) {
                statusBar()->showMessage("当前笔记有新的编辑，已取消打开其他文件。",3500);
                return;
            }
            NoteReadResult note;
            try {
                note=watcher->result();
            } catch (...) {
                note.error="无法载入笔记，请确认系统有足够的可用内存。";
            }
            if (!note.error.isEmpty()) {
                QMessageBox::warning(this,"打开失败",note.error);
                return;
            }
            Load(fullPath,note);
        });
        watcher->setFuture(QtConcurrent::run(readNote,fullPath));
    }

    ~Window() override {
        cancelOpen();
    }
    Window()
    { // 开始处理
        setWindowFlag(Qt::FramelessWindowHint);
        resize(1120,800); ///< 默认尺寸
        setMinimumSize(600,400); ///< 避免按钮重叠
        setWindowIcon(QIcon(":/PineNote.ico")); ///< 原版图标
        setMenuWidget(new TitleStrip(this));
        m_pPaper=new Paper(m_objTheme,this); ///< 创建编辑器
        m_pOutline=new OutlineTree(m_objTheme,this); ///< 创建大纲
        m_pOutline->setHeaderHidden(true); ///< 隐藏列名
        m_pOutline->setTextElideMode(Qt::ElideRight); ///< 超宽标题
        auto *pRoot=new QWidget(this); ///< 主容器
        setCentralWidget(pRoot); ///< 主窗口接管
        auto *pLayout=new QHBoxLayout(pRoot); ///< 左右布局
        pLayout->setContentsMargins(0,0,0,0); ///< 贴边
        pLayout->setSpacing(0); ///< 侧栏边界
        auto *pSide=new QWidget(pRoot); ///< 左侧容器
        pSide->setObjectName("panel"); ///< 主题背景
        pSide->setFixedWidth(221); ///< 统一旧版宽度
        auto *pColumn=new QVBoxLayout(pSide); ///< 大纲纵向排列
        m_pCaption=new QLabel(pSide); ///< 标题数量
        m_pCaption->setObjectName("heading"); ///< 强调色
        m_pCaption->setFixedHeight(50); ///< 标题留白
        pColumn->setContentsMargins(9,0,9,6); ///< 对齐原版大纲
        pColumn->setSpacing(0); ///< 标题已包含留白
        pColumn->addWidget(m_pCaption); ///< 标题
        pColumn->addWidget(m_pOutline); ///< 大纲树
        m_pSidebar=new Sidebar(pSide,pRoot); ///< 统一四页容器
        m_pSidebar->m_fnOpen=[this](const QString &_strFile) ///< 打开关联文件
        { // 开始处理
            Open(_strFile); ///< 统一处理未保存内容
        }; // 结束当前作用域
        m_pSidebar->m_fnSettings=[this]() ///< 设置入口
        { // 开始处理
            Settings(); ///< 模态草稿
        }; // 结束当前作用域
        m_pSidebar->m_fnFolder=[this](const QString &_strDir) ///< 保存目录
        { // 开始处理
            m_objPrefs.m_strFolder=_strDir; ///< 用户选择
            if (!m_objPrefs.Save()) ///< 写入失败
            { // 开始处理
                statusBar()->showMessage("无法记住目录",3000); ///< 保留当前会话
            } // 结束当前作用域
        }; // 结束当前作用域
        m_pSidebar->m_fnSwitch=[this](int _nPage) ///< 侧栏切换
        { // 开始处理
            m_mapActions.value("大纲")->setChecked(_nPage==0); ///< 同步工具栏
            if (_nPage==1) ///< 展示文件页时读取目录
            { // 开始处理
                QString strDir=m_objPrefs.m_strFolder; ///< 优先记忆目录
                if (strDir.isEmpty()&&!m_strFile.isEmpty()) ///< 已打开笔记
                { // 开始处理
                    strDir=QFileInfo(m_strFile).absolutePath(); ///< 默认当前文件夹
                } // 结束当前作用域
                m_pSidebar->Browse(strDir); ///< 后台枚举
            } // 结束当前作用域
            if (_nPage==0||_nPage<0) ///< 回到编辑环境
            { // 开始处理
                m_pPaper->setFocus();
                Refresh(); ///< 显示待更新大纲
                FollowHeading(); ///< 定位章节
            } // 结束当前作用域
        }; // 结束当前作用域
        pLayout->addWidget(m_pSidebar); ///< 放置导航
        m_pArea=new PaperArea(m_pPaper,pRoot); ///< 统一管理边距
        pLayout->addWidget(m_pArea,1); ///< 填充剩余空间
        m_pArea->SetMargin(m_objPrefs.m_nMargin); ///< 使用独立配置
        statusBar()->setFixedHeight(35); ///< 原版底栏高度
        auto *pIdentity=new QPushButton("登录 / 注册",this); ///< 预留账号位置
        pIdentity->setObjectName("identity"); ///< 强调文字
        pIdentity->setFixedWidth(208); // 为左侧留白、昵称和状态标记预留完整宽度
        statusBar()->addWidget(pIdentity); ///< 底栏左侧
        m_pSummary=new QLabel(this); ///< 字数区域
        statusBar()->addPermanentWidget(m_pSummary); ///< 与编辑器独立刷新
        statusBar()->setSizeGripEnabled(false); ///< 去除拖柄
        m_pTools=new ToolStrip(m_objTheme,this); ///< 工具栏使用主窗口色板
        addToolBar(m_pTools); ///< 工具栏
        m_pTools->setMovable(false); ///< 固定工具栏
        m_pTools->setIconSize(QSize(23,23)); ///< 图标区域
        m_pTools->setContextMenuPolicy(Qt::PreventContextMenu); ///< 固定可见
        stopOpening=new QShortcut(QKeySequence(Qt::Key_Escape),this);
        stopOpening->setEnabled(false);
        connect(stopOpening,&QShortcut::activated,this,[this]() {
            cancelOpen();
            m_pPaper->setFocus();
        });
        Action("新建",QKeySequence::New,[this]() ///< 清空
        { // 开始处理
            if (Leave()) ///< 保护修改
            { // 开始处理
                cancelOpen();
                Load("",{}); ///< 创建空文档
            } // 结束当前作用域
        }); // 结束当前作用域
        Action("打开",QKeySequence::Open,[this]() ///< 选择文件
        { // 开始处理
            cancelOpen();
            Open(QFileDialog::getOpenFileName(this,"打开笔记",{},"笔记 (*.md *.markdown *.txt);;所有文件 (*)")); ///< 支持文本
        }); // 结束当前作用域
        Action("保存",QKeySequence::Save,[this]() ///< 原路径保存
        { // 开始处理
            Save(false); ///< 原子写入
        }); // 结束当前作用域
        Action("另存为",QKeySequence("Ctrl+Shift+S"),[this]() ///< 指定路径
        { // 开始处理
            Save(true); ///< 新路径
        }); // 结束当前作用域
        for (const auto &strName:{QString("导出长图"),QString("导出 PDF / DOCX")}) ///< 保持原版导出位置
        { // 开始处理
            auto *pExport=m_pTools->addAction(strName); ///< 预留原图标
            const bool picture=strName=="导出长图";
            pExport->setToolTip(picture?"导出长图 · PNG / JPEG":"导出文档 · PDF / DOCX");
            connect(pExport,&QAction::triggered,this,[this,picture](){ exportNote(picture); });
            m_mapActions.insert(strName,pExport); ///< 同步七套配色
        } // 结束当前作用域
        m_pTools->addSeparator(); ///< 分组
        auto *pToggle=Action("大纲",{},[this]() ///< 大纲快捷入口
        { // 开始处理
            m_pSidebar->Navigate(0); ///< 与导航使用相同切换路径
        }); // 结束当前作用域
        pToggle->setCheckable(true); ///< 显示当前状态
        pToggle->setChecked(true); ///< 默认打开
        m_pTools->addSeparator(); ///< 格式按钮
        const QString c_strTick=QString(QChar(96)); ///< 行内符号
        const QString c_strFence="\n"+c_strTick.repeated(3)+"\n"; ///< 围栏
        const QList<QStringList> c_lstFormats={{"标题","## ","",""},{"加粗","**","**","Ctrl+B"},{"斜体","*","*","Ctrl+I"},{"行内代码",c_strTick,c_strTick,""},{"代码块",c_strFence,c_strFence,""},{"引用","> ","",""}}; ///< 旧版顺序
        for (const auto &lstItem:c_lstFormats) ///< 动作共享包裹逻辑
        { // 开始处理
            Action(lstItem[0],QKeySequence(lstItem[3]),[this,lstItem]() ///< 按值捕获配置
            { // 开始处理
                if (lstItem[0]=="标题") {
                    const auto line=m_pPaper->document()->findBlock(m_pPaper->textCursor().selectionStart()).text();
                    static const QRegularExpression prefix(R"(^ {0,3}(#{1,6})(?:\s+|$))");
                    const auto hit=prefix.match(line);
                    Wrap(hit.hasMatch()?hit.captured(1)+" ":lstItem[1],{});
                } else {
                    Wrap(lstItem[1],lstItem[2]);
                }
            }); // 结束当前作用域
        } // 结束当前作用域
        for (const auto &item:c_lstFormats) {
            m_mapActions.value(item[0])->setCheckable(true);
        }
        // 同一次拖选会同时发出光标和选区信号，状态只计算一次。
        auto checkFormat=[this] {
            const auto cursor=m_pPaper->textCursor();
            if (formatStart!=cursor.selectionStart()||formatEnd!=cursor.selectionEnd()) {
                syncFormatButtons();
            }
        };
        connect(m_pPaper,&QTextEdit::cursorPositionChanged,this,checkFormat);
        connect(m_pPaper,&QTextEdit::selectionChanged,this,checkFormat);
        auto headingAction=m_mapActions.value("标题");
        auto headingMenu=new QMenu(m_pTools);
        for (int level=1;level<=6;++level) {
            auto entry=headingMenu->addAction(QString("H%1     %2级标题").arg(level).arg(QString("一二三四五六")[level-1]));
            m_mapActions.insert(QString("一二三四五六").mid(level-1,1)+"级标题",entry);
            entry->setData(level);
            entry->setCheckable(true);
            connect(entry,&QAction::triggered,this,[this,level]() {
                Wrap(QString(level,'#')+" ",{});
            });
        }
        setupEditingActions(headingMenu);
        headingAction->setMenu(headingMenu);
        if (auto button=qobject_cast<QToolButton*>(m_pTools->widgetForAction(headingAction))) {
            button->setObjectName("headingButton");
            button->setPopupMode(QToolButton::MenuButtonPopup);
        }
        m_pTools->addSeparator();
        auto *pMode=Action("源码 / 高亮",{},[this]() ///< 切换模式
        { // 开始处理
            m_pPaper->commitPendingInput();
            m_bAutomatic=false; ///< 显式选择优先于自动规则
            m_bPlain=!m_bPlain; ///< 更新状态
            m_pPaper->Mode(m_bPlain,m_objPrefs.m_bLiteral); ///< 无损切换
            syncFormatButtons();
            Refresh(); ///< 更新状态栏
        }); // 结束当前作用域
        pMode->setCheckable(true); ///< 选中高亮
        auto *pGap=new QWidget(m_pTools); ///< 右侧弹性间距
        pGap->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Preferred); ///< 占用剩余空间
        m_pTools->addWidget(pGap); ///< 设置间隔
        m_pThemes=new QComboBox(m_pTools); ///< 阶段验收主题入口
        m_pThemes->addItems(m_objTheme.m_lstNames); ///< 加载七套主题
        m_pThemes->setCurrentIndex(m_objPrefs.m_nTheme); ///< 雾蓝
        m_pThemes->hide(); ///< 主题统一从设置页切换
        auto *pAccount=new QPushButton("登录",m_pTools); ///< 原版账号位置
        pAccount->setObjectName("account"); ///< 主题强调色
        m_pTools->addWidget(pAccount); ///< 靠右显示
        social=new SocialPanel(m_pSidebar,pAccount,pIdentity,m_objTheme,this,m_objPrefs); ///< 由侧栏托管会话
        connect(m_pThemes,&QComboBox::currentIndexChanged,this,[this](int _nTheme) ///< 快速切换
        { // 开始处理
            m_objPrefs.m_nTheme=_nTheme; ///< 记录选项
            ApplyTheme(_nTheme); ///< 立即应用
            if (!m_objPrefs.Save()) ///< 写入失败
            { // 开始处理
                statusBar()->showMessage("无法保存主题",3000); ///< 提示
            } // 结束当前作用域
        }); // 结束当前作用域
        connect(m_pPaper->document(),&QTextDocument::contentsChange,this,[this](int position,int removed,int added) {
            if (m_pPaper->updatingFormats||(!removed&&!added)) {
                return;
            }
            // 真实编辑立即取消后台读取，包括字数相同的替换。Qt 文档版本号也会随重新高亮增加。
            if (opening) {
                cancelOpen();
                statusBar()->showMessage("当前笔记有新的编辑，已取消打开其他文件。",3500);
            }
            // Delete 或撤销可能只改动右侧标记，不移动光标。
            formatStart=-1;
            if (!m_bDirtyOutline) {
                m_bDirtyOutline=!outline.update(m_pPaper->document(),position,added,m_pPaper->m_bComposing);
            }
        });
        connect(m_pPaper,&QTextEdit::cursorPositionChanged,this,&Window::FollowHeading); ///< 正常输入只查找当前标题
        m_pPaper->afterComposition=[this] {
            syncFormatButtons();
            FollowHeading();
        };
        m_objDelay.setSingleShot(true); ///< 避免重复刷新
        m_objDelay.setInterval(160); ///< 合并输入
        connect(&m_objDelay,&QTimer::timeout,this,&Window::Refresh); ///< 延迟刷新
        connect(m_pPaper,&QTextEdit::textChanged,this,[this,checkFormat]() {
            if (m_pPaper->updatingFormats) {
                return;
            }
            if (m_pPaper->document()->isLayoutEnabled()) {
                checkFormat();
            }
            m_objDelay.start(); ///< 重新计时
        }); // 结束当前作用域
        connect(m_pOutline,&QTreeWidget::itemClicked,this,[this](QTreeWidgetItem *_pItem,int) ///< 跳到标题
        { // 开始处理
            QTextCursor objCursor(m_pPaper->document()); ///< 使用当前文档
            if (m_bDirtyOutline) {
                Refresh();
                return;
            }
            const auto c_objLine=m_pPaper->document()->findBlockByNumber(outline.lineFor(_pItem)); ///< 实时位置
            if (!c_objLine.isValid()) ///< 编辑过程中标题发生变化
            { // 开始处理
                return; ///< 等待重建
            } // 结束当前作用域
            objCursor.setPosition(c_objLine.position()+qMin(c_objLine.length()-1,_pItem->data(0,Qt::UserRole+2).toInt())); ///< 避免过期下标
            m_pPaper->setTextCursor(objCursor); ///< 定位
            m_pPaper->ensureCursorVisible(); ///< 滚到标题
            m_pPaper->setFocus(); ///< 继续输入
        }); // 结束当前作用域
        m_pPaper->m_fnTyped=[this](int _nCount)
        { // 开始处理
            social->credit(_nCount);
            m_objDelay.start(); ///< 刷新反馈
        }; // 结束当前作用域
        BindKeys(); ///< 恢复快捷键
        ApplyTheme(m_objPrefs.m_nTheme); ///< 恢复主题
        ResizeEdge::install(this);
        Load("",NoteReadResult::decode(ReadBytes(":/demo.md"))); ///< 加载示例
        QTimer::singleShot(0,this,&Window::Refresh);
#ifndef PINE_CHECK
        QTimer::singleShot(20,social,&SocialPanel::restoreLogin);
#endif ///< 首次显示后立即填充可见大纲
    } // 结束当前作用域
}; // 结束当前作用域
#endif // _PINENOTE_WINDOW_H_
