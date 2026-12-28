// Copyright (c) 2026 zaxen
// 编辑器主窗口、偏好联动、文件保护与大纲导航。
#ifndef _PINENOTE_WINDOW_H_
#define _PINENOTE_WINDOW_H_
#include "NoteExport.h"
#include "Chrome.h"
#include "OutlineIndex.h"
#include "NoteReader.h"
#include "Paper.h"
#include "Sidebar.h"
#include "Formatting.h"
#include "SocialPanel.h"

class PaperArea : public QWidget
{
    int m_nMargin=32;
public:
    PaperArea(Paper *_pPaper,QWidget *_pParent):QWidget(_pParent)
    {
        auto *pBox=new QVBoxLayout(this);
        pBox->setSizeConstraint(QLayout::SetNoConstraint);
        pBox->addWidget(_pPaper);
        setMinimumWidth(220);
        SetMargin(m_nMargin);
    }

    // 窄窗口优先保留正文宽度。留白放在编辑器内部，让滚动条紧贴右边。
    void SetMargin(int _nPixels)
    {
        m_nMargin=qBound(0,_nPixels,500);
        int nInset=qMin(m_nMargin,qMax(0,(width()-240)/2));
        layout()->setContentsMargins(0,0,0,0);
        static_cast<Paper*>(layout()->itemAt(0)->widget())->setPageInset(nInset);
    }
    void resizeEvent(QResizeEvent *_pEvent) override
    {
        QWidget::resizeEvent(_pEvent);
        SetMargin(m_nMargin);
    }
};

class ToolStrip : public QToolBar
{
    const Theme &m_objColors;
public:
    ToolStrip(const Theme &_objColors,QMainWindow *_pParent):QToolBar("编辑",_pParent),m_objColors(_objColors)
    {
        setFixedHeight(56);
    }

    // 只合并可见按钮的边界，分隔符和溢出菜单不计入组内底色。
    void paintEvent(QPaintEvent *_pEvent) override
    {
        QToolBar::paintEvent(_pEvent);
        QPainter objPen(this);
        objPen.setRenderHint(QPainter::Antialiasing);
        objPen.setPen(Qt::NoPen);
        objPen.setBrush(m_objColors.m_clrPanel);
        QRect rcGroup;
        for (auto *pAction:actions())
        {
            auto *pItem=widgetForAction(pAction);
            if (pItem&&pItem->isVisible()&&qobject_cast<QToolButton*>(pItem)&&!pAction->isSeparator())
            {
                rcGroup=rcGroup.united(pItem->geometry());
            }
            else if (!rcGroup.isEmpty())
            {
                objPen.drawRoundedRect(rcGroup.adjusted(-3,-3,3,3),11,11);
                rcGroup=QRect();
            }
        }
        if (!rcGroup.isEmpty())
        {
            objPen.drawRoundedRect(rcGroup.adjusted(-3,-3,3,3),11,11);
        }
    }
};

class Window : public QMainWindow
{
    Preferences m_objPrefs=Preferences::Load();
    Sidebar *m_pSidebar=nullptr;
    PaperArea *m_pArea=nullptr;
    OutlineIndex outline;
    bool resetFolds=true;
    bool m_bDirtyOutline=true;
    bool m_bAutomatic=false;
    Theme m_objTheme;
    Paper *m_pPaper=nullptr;
    QTreeWidget *m_pOutline=nullptr;
    QLabel *m_pSummary=nullptr;
    QLabel *m_pCaption=nullptr;
    QToolBar *m_pTools=nullptr;
    QComboBox *m_pThemes=nullptr;
    QTimer m_objDelay;
    QMap<QString,QAction*> m_mapActions;
    QString m_strFile;
    QByteArray m_bufDisk;
    bool m_bBom=false;
    bool m_bCrLf=true;
    bool m_bPlain=false;
    QFutureWatcher<NoteReadResult> *opening=nullptr;
    QShortcut *stopOpening=nullptr;
    QString loadStatus;
    SocialPanel *social=nullptr;

    QAction *Action(const QString &_strName,const QKeySequence &_objKey,const std::function<void()> &_fnRun)
    {
        auto *pAction=m_pTools->addAction(_strName);
        pAction->setShortcut(_objKey);
        pAction->setToolTip(_strName+" "+_objKey.toString(QKeySequence::NativeText));
        connect(pAction,&QAction::triggered,this,_fnRun);
        m_mapActions.insert(_strName,pAction);
        return pAction;
    }

    // 输入法组词和语言框编辑期间，工具栏不能改写正文。
    void Wrap(const QString &_strLeft,const QString &_strRight)
    {
        if (m_pPaper->m_bComposing||m_pPaper->m_pLanguage) {
            return;
        }
        ToggleFormat(*m_pPaper,_strLeft,_strRight);
        syncFormatButtons();
    }

    // 先提交输入法候选词，确保导出内容和编辑区一致。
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
        // 超长行不解析行内标记，只沿用高亮器已经识别的围栏状态。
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
            auto tip=item.name=="打开"?QStringLiteral("打开文件"):item.name;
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

    QPointer<OptionsDialog> settingsDialog;

    void Settings(bool keyboard=false) {
        m_pPaper->commitPendingInput();
        if (!settingsDialog) {
            auto dialog=new OptionsDialog(m_objPrefs,m_objTheme,this);
            settingsDialog=dialog;
            // 草稿收起期间可能切换目录或登录账号，保存时保留主窗口的最新状态。
            dialog->beforeSave=[this,initial=m_objPrefs](Preferences &pending) {
                pending.m_strFolder=m_objPrefs.m_strFolder;
                pending.sidebarWidth=m_objPrefs.sidebarWidth;
                if (pending.m_bRemember==initial.m_bRemember) {
                    pending.m_bRemember=m_objPrefs.m_bRemember;
                }
                if (pending.m_bPresence==initial.m_bPresence) {
                    pending.m_bPresence=m_objPrefs.m_bPresence;
                }
                if (pending.m_nTheme==initial.m_nTheme) {
                    pending.m_nTheme=m_objPrefs.m_nTheme;
                }
            };
            connect(dialog,&QDialog::finished,this,[this,dialog](int result) {
                settingsDialog=nullptr;
                dialog->deleteLater();
                if (result==QDialog::Accepted) {
                    applySettings(dialog->Result());
                }
            });
        }
        if (keyboard) {
            settingsDialog->showShortcuts();
        }
        settingsDialog->show();
        settingsDialog->raise();
        settingsDialog->activateWindow();
    }

    void applySettings(const Preferences &saved) {
        const auto previous=m_objPrefs;
        m_objPrefs=saved;
        if (previous.m_bRemember!=m_objPrefs.m_bRemember||previous.m_bPresence!=m_objPrefs.m_bPresence||
            previous.m_bAlerts!=m_objPrefs.m_bAlerts) {
            social->settingsChanged(previous);
        }
        const QSignalBlocker c_objLock(m_pThemes);
        m_pThemes->setCurrentIndex(m_objPrefs.m_nTheme);
        const bool previousPlain=m_bPlain;
        const bool marginChanged=previous.m_nMargin!=m_objPrefs.m_nMargin;
        if (m_bAutomatic&&previous.m_bFast!=m_objPrefs.m_bFast)
        {
            m_bPlain=m_objPrefs.m_bFast;
            m_mapActions.value("源码 / 高亮")->setChecked(m_bPlain);
        }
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
                m_pPaper->applySizes(m_objPrefs.sizes);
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
    }

    // 标题折叠时定位到可见的父级，跟随光标不会强行展开大纲。
    void FollowHeading()
    {
        if (m_bDirtyOutline||m_pPaper->m_bComposing||!m_pOutline->isVisible())
        {
            return;
        }
        auto pItem=outline.nearest(m_pPaper->textCursor().blockNumber());
        if (!pItem) {
            m_pOutline->setCurrentItem(nullptr);
            return;
        }
        for (auto *pParent=pItem->parent();pParent!=nullptr;pParent=pParent->parent())
        {
            if (!pParent->isExpanded())
            {
                pItem=pParent;
            }
        }
        if (m_pOutline->currentItem()!=pItem)
        {
            m_pOutline->setCurrentItem(pItem);
        }
    }

    void ApplyTheme(int _nIndex)
    {
        m_pPaper->applySizes(m_objPrefs.sizes);
        m_pPaper->m_pSyntax->faces=m_objPrefs.faces;
        m_objTheme.Apply(_nIndex);
        m_pSidebar->Recolor(m_objTheme);
        if (auto account=m_pTools->findChild<QPushButton*>("account")) {
            const auto person="...###.../..#+++#../..#+++#../...###.../........./..#####../.#+++++#./#+++++++#/#.......#";
            account->setIcon(QIcon(new PixelIcon(person,m_objTheme.m_clrAccent,m_objTheme.m_clrMuted)));
            account->setIconSize(QSize(18,18));
        }
        for (auto it=m_mapActions.cbegin();it!=m_mapActions.cend();++it)
        {
            if (m_objTheme.m_mapSprites.contains(it.key())) {
                it.value()->setIcon(QIcon(new PixelIcon(m_objTheme.m_mapSprites.value(it.key()),m_objTheme.m_clrInk,m_objTheme.m_clrAccent)));
            }
        }
        m_pPaper->Mode(m_bPlain,m_objPrefs.m_bLiteral);
        activeHeading=-1;
        syncFormatButtons();
        m_objDelay.start();
    }

    // 输入法组词时推迟刷新，大纲不可见时只更新标题和字数。
    void Refresh()
    {
        if (m_pPaper->m_bComposing)
        {
            m_objDelay.start();
            return;
        }
        QTextDocument *pDoc=m_pPaper->document();
        const QString c_strTitle=m_strFile.isEmpty()?"未命名.md":QFileInfo(m_strFile).fileName();
        setWindowTitle((pDoc->isModified()?QString("● "):QString())+c_strTitle+"  —  PineNote");
        m_pSummary->setText(QString("%1      %2      %3 字符      UTF-8    ").arg(pDoc->isModified()?"未保存":m_strFile.isEmpty()?"本地编辑":"已保存").arg(m_bPlain?(m_bAutomatic?"轻量源码":"源码"):"Markdown").arg(pDoc->characterCount()-1));
        if (!m_bDirtyOutline||!m_pOutline->isVisible())
        {
            return;
        }

        int fenceState=0;
        // 相同标题按出现次序区分，重建大纲时恢复各自的折叠状态。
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
        const int c_nScroll=m_pOutline->verticalScrollBar()->value();
        m_pOutline->setUpdatesEnabled(false);
        outline.reset(pDoc->blockCount());
        m_pOutline->clear();
        QList<QTreeWidgetItem*> lstParents{m_pOutline->invisibleRootItem()};
        int nCount=0;
        for (auto objBlock=pDoc->begin();objBlock.isValid();objBlock=objBlock.next())
        {
            if (!OutlineIndex::possibleMarker(objBlock)) {
                continue;
            }
            const auto c_strLine=objBlock.text();
            if (OutlineIndex::isMarker(c_strLine))
            {
                outline.addMarker(objBlock.blockNumber());
            }
            // 围栏内的井号属于代码，不能作为标题加入大纲。
            if (fenceState) {
                if (CodeFence::closing(c_strLine,fenceState)) {
                    fenceState=0;
                }
                continue;
            }
            fenceState=CodeFence::opening(c_strLine);
            const auto c_objTitle=OutlineIndex::titlePattern().match(c_strLine);
            if (!c_objTitle.hasMatch())
            {
                continue;
            }
            const int c_nDepth=c_objTitle.capturedLength(1);
            while (lstParents.size()>1&&lstParents.last()->data(0,Qt::UserRole+1).toInt()>=c_nDepth)
            {
                lstParents.removeLast();
            }
            auto *pItem=new QTreeWidgetItem(lstParents.last(),{c_objTitle.captured(2).trimmed()});
            pItem->setData(0,Qt::UserRole+1,c_nDepth);
            outline.addHeading(objBlock.blockNumber(),pItem);
            pItem->setData(0,Qt::UserRole+2,c_objTitle.capturedStart(2));
            pItem->setExpanded(folded.isEmpty()||!folded.contains({pItem->text(0),occurrences[pItem->text(0)]++}));
            lstParents.append(pItem);
            ++nCount;
        }
        m_pCaption->setText(QString("   文档大纲    %1").arg(nCount));
        m_pOutline->verticalScrollBar()->setValue(c_nScroll);
        m_bDirtyOutline=false;
        FollowHeading();
        m_pOutline->setUpdatesEnabled(true);
    }

    // 保存原始字节、换行和编码标记，清空上一份笔记的图片缓存与折叠状态。
    void Load(const QString &_strPath,const NoteReadResult &note)
    {
        m_strFile=_strPath;
        m_bufDisk=note.bytes;
        m_bBom=note.bytes.startsWith("\xef\xbb\xbf");
        m_bCrLf=_strPath.isEmpty()||note.crlf;
        m_pPaper->m_pSyntax->m_strRoot=_strPath.isEmpty()?QString():QFileInfo(_strPath).absolutePath();
        m_pPaper->m_pSyntax->m_objImages.clear();
        m_bAutomatic=note.large;
        m_bPlain=m_objPrefs.m_bFast&&m_bAutomatic;
        resetFolds=true;
        m_bDirtyOutline=true;
        m_mapActions.value("源码 / 高亮")->setChecked(m_bPlain);
        m_pPaper->m_pSyntax->m_bPlain=m_bPlain;
        m_pPaper->loadNote(note.text,m_bPlain,m_objPrefs.m_bLiteral);
        m_pPaper->document()->setModified(false);
        syncFormatButtons();
        m_pPaper->setFocus();
        Refresh();
    }

    // 保存前结束未完成的输入和后台打开操作，避免写入旧内容。
    bool Save(bool _bAs)
    {
        cancelOpen();
        m_pPaper->commitPendingInput();
        QString strPath=m_strFile;
        if (_bAs||strPath.isEmpty())
        {
            strPath=QFileDialog::getSaveFileName(this,"另存为",strPath.isEmpty()?"未命名.md":strPath,"Markdown (*.md);;文本文件 (*.txt)");
        }
        if (strPath.isEmpty())
        {
            return false;
        }
        // 覆盖原文件前比较磁盘快照，防止丢失其他程序刚写入的改动。
        if (strPath.compare(m_strFile,Qt::CaseInsensitive)==0&&!matchesNoteSnapshot(strPath,m_bufDisk)) {
            QMessageBox::warning(this,"PineNote","原文件已被外部修改或移动，请另存为其他文件。");
            return false;
        }
        // 未修改的笔记保留原始字节。编辑过的笔记沿用打开时的换行和 BOM。
        QByteArray bufData=m_bufDisk;
        if (m_pPaper->document()->isModified())
        {
            QString strText=m_pPaper->document()->toRawText().replace(QChar::ParagraphSeparator,'\n');
            if (m_bCrLf)
            {
                strText.replace("\n","\r\n");
            }
            bufData=strText.toUtf8();
            if (m_bBom)
            {
                bufData.prepend("\xef\xbb\xbf");
            }
        }
        QSaveFile objSave(strPath);
        if (!objSave.open(QIODevice::WriteOnly)||objSave.write(bufData)!=bufData.size()||!objSave.commit())
        {
            QMessageBox::warning(this,"保存失败",objSave.errorString());
            return false;
        }
        m_strFile=strPath;
        m_bufDisk=bufData;
        m_pPaper->document()->setModified(false);
        m_pPaper->m_pSyntax->m_strRoot=QFileInfo(strPath).absolutePath();
        Refresh();
        return true;
    }

    bool Leave()
    {
        m_pPaper->commitPendingInput();
        if (!m_pPaper->document()->isModified())
        {
            return true;
        }
        auto eAnswer=QMessageBox::question(this,"PineNote","保存当前文档的修改吗？",QMessageBox::Save|QMessageBox::Discard|QMessageBox::Cancel);
        return eAnswer==QMessageBox::Discard||(eAnswer==QMessageBox::Save&&Save(false));
    }

    // 关闭时分别确认账号进度和笔记正文，任一项未处理完都允许返回编辑器。
    void closeEvent(QCloseEvent *_pEvent) override
    {
        cancelOpen();
        if (social&&!social->flush()) {
            QMessageBox::warning(this,"PineNote","经验尚未保存，请检查磁盘空间后重试。");
            _pEvent->ignore();
            return;
        }
        if (Leave())
        {
            _pEvent->accept();
        }
        else
        {
            _pEvent->ignore();
        }
    }

public:
    void openPath(const QString &path) {
        const QFileInfo info(path);
        if (info.isDir()) {
            m_pSidebar->openFolder(info.absoluteFilePath());
        } else {
            Open(info.absoluteFilePath());
        }
    }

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

    // 新请求替换上一次打开操作，只有当前任务可以更新状态栏和正文。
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

    void resizeEvent(QResizeEvent *event) override {
        if (m_pSidebar) {
            m_pSidebar->fitWindow(event->size().width());
        }
        QMainWindow::resizeEvent(event);
    }

    ~Window() override {
        cancelOpen();
    }
    Window()
    {
        setWindowFlag(Qt::FramelessWindowHint);
        new WindowOutline(this,10);
        resize(1120,800);
        setMinimumSize(600,400);
        setWindowIcon(QIcon(":/PineNote.ico"));
        setMenuWidget(new TitleStrip(this));
        m_pPaper=new Paper(m_objTheme,this);
        m_pOutline=new PixelTree<QTreeWidget>(m_objTheme,this);
        m_pOutline->setHeaderHidden(true);
        m_pOutline->setTextElideMode(Qt::ElideRight);
        auto *pRoot=new QWidget(this);
        setCentralWidget(pRoot);
        auto *pLayout=new QHBoxLayout(pRoot);
        pLayout->setContentsMargins(0,0,0,0);
        pLayout->setSpacing(0);
        auto *pSide=new QWidget(pRoot);
        pSide->setObjectName("panel");
        auto *pColumn=new QVBoxLayout(pSide);
        m_pCaption=new QLabel(pSide);
        m_pCaption->setObjectName("heading");
        m_pCaption->setFixedHeight(50);
        pColumn->setContentsMargins(9,0,9,6);
        pColumn->setSpacing(0);
        pColumn->addWidget(m_pCaption);
        pColumn->addWidget(m_pOutline);
        m_pSidebar=new Sidebar(pSide,pRoot,m_objTheme);
        m_pSidebar->setPreferredWidth(m_objPrefs.sidebarWidth);
        m_pSidebar->fitWindow(width());
        m_pSidebar->widthChanged=[this](int width) {
            if (m_objPrefs.sidebarWidth!=width) {
                m_objPrefs.sidebarWidth=width;
                if (!m_objPrefs.Save()) {
                    statusBar()->showMessage("无法保存侧栏宽度",3000);
                }
            }
        };
        m_pSidebar->m_fnOpen=[this](const QString &_strFile)
        {
            Open(_strFile);
        };
        m_pSidebar->m_fnSettings=[this]()
        {
            Settings();
        };
        m_pSidebar->m_fnFolder=[this](const QString &_strDir)
        {
            m_objPrefs.m_strFolder=_strDir;
            if (!m_objPrefs.Save())
            {
                statusBar()->showMessage("无法记住目录",3000);
            }
        };
        // 进入文件页时再选择扫描目录，返回大纲时恢复正文焦点。
        m_pSidebar->m_fnSwitch=[this](int _nPage)
        {
            m_mapActions.value("大纲")->setChecked(_nPage==0);
            if (_nPage==1)
            {
                QString strDir=m_objPrefs.m_strFolder;
                if (strDir.isEmpty()&&!m_strFile.isEmpty())
                {
                    strDir=QFileInfo(m_strFile).absolutePath();
                }
                m_pSidebar->Browse(strDir);
            }
            if (_nPage==0||_nPage<0)
            {
                m_pPaper->setFocus();
                Refresh();
                FollowHeading();
            }
        };
        pLayout->addWidget(m_pSidebar);
        m_pArea=new PaperArea(m_pPaper,pRoot);
        pLayout->addWidget(m_pArea,1);
        m_pArea->SetMargin(m_objPrefs.m_nMargin);
        statusBar()->setFixedHeight(35);
        auto *pIdentity=new QPushButton("登录 / 注册",this);
        pIdentity->setObjectName("identity");
        pIdentity->setFixedWidth(208); // 为左侧留白、昵称和状态标记预留完整宽度
        statusBar()->addWidget(pIdentity);
        m_pSummary=new QLabel(this);
        statusBar()->addPermanentWidget(m_pSummary);
        statusBar()->setSizeGripEnabled(false);
        m_pTools=new ToolStrip(m_objTheme,this);
        addToolBar(m_pTools);
        m_pTools->setMovable(false);
        m_pTools->setIconSize(QSize(23,23));
        m_pTools->setContextMenuPolicy(Qt::PreventContextMenu);
        // 只在读取笔记期间接管 Esc，避免干扰其他控件。
        stopOpening=new QShortcut(QKeySequence(Qt::Key_Escape),this);
        stopOpening->setEnabled(false);
        connect(stopOpening,&QShortcut::activated,this,[this]() {
            cancelOpen();
            m_pPaper->setFocus();
        });
        Action("新建",QKeySequence::New,[this]()
        {
            if (Leave())
            {
                cancelOpen();
                Load("",{});
            }
        });
        Action("打开",QKeySequence::Open,[this]()
        {
            cancelOpen();
            Open(QFileDialog::getOpenFileName(this,"打开笔记",{},"笔记 (*.md *.markdown *.txt);;所有文件 (*)"));
        });
        Action("打开文件夹",{},[this] {
            m_pSidebar->chooseFolder();
        });
        Action("保存",QKeySequence::Save,[this]()
        {
            Save(false);
        });
        Action("另存为",QKeySequence("Ctrl+Shift+S"),[this]()
        {
            Save(true);
        });
        Action("发送给好友",{},[this] {
            if (isOpening()) {
                statusBar()->showMessage("请等待笔记打开后再发送",3000);
                return;
            }
            m_pPaper->commitPendingInput();
            const auto name=m_strFile.isEmpty()?QStringLiteral("未命名.md"):QFileInfo(m_strFile).fileName();
            if (m_pPaper->document()->characterCount()>NoteBundle::textLimit+1) {
                statusBar()->showMessage("只读笔记暂时支持 2 MiB 以内的正文",5000);
                return;
            }
            if (social->sendNote(name,m_pPaper->toPlainText().toUtf8(),m_pPaper->m_pSyntax->m_strRoot)) {
                statusBar()->showMessage("已创建只读邀请，请在好友消息中查看送达状态",4500);
            }
        });
        for (const auto &strName:{QString("导出长图"),QString("导出 PDF / DOCX")})
        {
            auto *pExport=m_pTools->addAction(strName);
            const bool picture=strName=="导出长图";
            pExport->setToolTip(picture?"导出长图 · PNG / JPEG":"导出文档 · PDF / DOCX");
            connect(pExport,&QAction::triggered,this,[this,picture](){ exportNote(picture); });
            m_mapActions.insert(strName,pExport);
        }
        m_pTools->addSeparator();
        auto *pToggle=Action("大纲",{},[this]()
        {
            m_pSidebar->Navigate(0);
        });
        pToggle->setCheckable(true);
        pToggle->setChecked(true);
        m_pTools->addSeparator();
        // 工具栏和快捷键复用同一组格式动作，选中状态由光标所在的标记决定。
        const QString c_strTick=QString(QChar(96));
        const QString c_strFence="\n"+c_strTick.repeated(3)+"\n";
        const QList<QStringList> c_lstFormats={{"标题","## ","",""},{"加粗","**","**","Ctrl+B"},{"斜体","*","*","Ctrl+I"},{"行内代码",c_strTick,c_strTick,""},{"代码块",c_strFence,c_strFence,""},{"引用","> ","",""}};
        for (const auto &lstItem:c_lstFormats)
        {
            Action(lstItem[0],QKeySequence(lstItem[3]),[this,lstItem]()
            {
                if (lstItem[0]=="标题") {
                    const auto line=m_pPaper->document()->findBlock(m_pPaper->textCursor().selectionStart()).text();
                    static const QRegularExpression prefix(R"(^ {0,3}(#{1,6})(?:\s+|$))");
                    const auto hit=prefix.match(line);
                    Wrap(hit.hasMatch()?hit.captured(1)+" ":lstItem[1],{});
                } else {
                    Wrap(lstItem[1],lstItem[2]);
                }
            });
        }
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
        auto *pMode=Action("源码 / 高亮",{},[this]()
        {
            m_pPaper->commitPendingInput();
            m_bAutomatic=false;
            m_bPlain=!m_bPlain;
            m_pPaper->Mode(m_bPlain,m_objPrefs.m_bLiteral);
            syncFormatButtons();
            Refresh();
        });
        pMode->setCheckable(true);
        auto *pGap=new QWidget(m_pTools);
        pGap->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Preferred);
        m_pTools->addWidget(pGap);
        m_pThemes=new QComboBox(m_pTools);
        m_pThemes->addItems(m_objTheme.m_lstNames);
        m_pThemes->setCurrentIndex(m_objPrefs.m_nTheme);
        m_pThemes->hide();
        auto *pAccount=new QPushButton("登录",m_pTools);
        pAccount->setObjectName("account");
        m_pTools->addWidget(pAccount);
        social=new SocialPanel(m_pSidebar,pAccount,pIdentity,m_objTheme,this,m_objPrefs);
        connect(m_pThemes,&QComboBox::currentIndexChanged,this,[this](int _nTheme)
        {
            m_objPrefs.m_nTheme=_nTheme;
            ApplyTheme(_nTheme);
            if (!m_objPrefs.Save())
            {
                statusBar()->showMessage("无法保存主题",3000);
            }
        });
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
        connect(m_pPaper,&QTextEdit::cursorPositionChanged,this,&Window::FollowHeading);
        m_pPaper->afterComposition=[this] {
            syncFormatButtons();
            FollowHeading();
        };
        m_objDelay.setSingleShot(true);
        m_objDelay.setInterval(160);
        connect(&m_objDelay,&QTimer::timeout,this,&Window::Refresh);
        connect(m_pPaper,&QTextEdit::textChanged,this,[this,checkFormat]() {
            if (m_pPaper->updatingFormats) {
                return;
            }
            if (m_pPaper->document()->isLayoutEnabled()) {
                checkFormat();
            }
            m_objDelay.start();
        });
        connect(m_pOutline,&QTreeWidget::itemClicked,this,[this](QTreeWidgetItem *_pItem,int)
        {
            QTextCursor objCursor(m_pPaper->document());
            // 刷新会重建树节点，旧条目不能再用于跳转。
            if (m_bDirtyOutline) {
                Refresh();
                return;
            }
            const auto c_objLine=m_pPaper->document()->findBlockByNumber(outline.lineFor(_pItem));
            if (!c_objLine.isValid())
            {
                return;
            }
            objCursor.setPosition(c_objLine.position()+qMin(c_objLine.length()-1,_pItem->data(0,Qt::UserRole+2).toInt()));
            m_pPaper->setTextCursor(objCursor);
            m_pPaper->ensureCursorVisible();
            m_pPaper->setFocus();
        });
        m_pPaper->m_fnTyped=[this](int _nCount)
        {
            social->credit(_nCount);
            m_objDelay.start();
        };
        BindKeys();
        ApplyTheme(m_objPrefs.m_nTheme);
        ResizeEdge::install(this);
        Load("",NoteReadResult::decode(ReadBytes(":/demo.md")));
        // 主窗口首次显示后才知道大纲是否可见。
        QTimer::singleShot(0,this,&Window::Refresh);
#ifndef PINE_CHECK
        QTimer::singleShot(20,social,&SocialPanel::restoreLogin);
#endif
    }
};
#endif // _PINENOTE_WINDOW_H_
