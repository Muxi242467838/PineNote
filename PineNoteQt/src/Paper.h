/**
 * Copyright (c) 2026 zaxen
 * @file Paper.h
 * @brief 编辑输入与混合内容绘制
 * @author zaxen
 * @date 2026-12-26
 * @version 开发中
 * @note 编辑输入与混合内容绘制
 */
#ifndef _PINENOTE_PAPER_H_ // 防止重复包含
#define _PINENOTE_PAPER_H_ ///< 头文件保护
#include "Markdown.h"
#include "DisplaySpacing.h" // 引入"Markdown.h"接口

class Paper : public QTextEdit ///< 原生文本编辑和输入法
{ // 开始处理
public: ///< 由主窗体协调
    Markdown *m_pSyntax; ///< 由文档托管
    std::function<void(int)> m_fnTyped; ///< 提交字符通知
    std::function<void()> afterComposition;
    bool m_bComposing=false; ///< 候选状态
    QPointer<QLineEdit> m_pLanguage; ///< 当前语言输入框
    QTextCursor m_objLabel; ///< 受文档变更跟踪的标签选区

    /**
     * @brief 保存或放弃围栏语言编辑
     * @param [IN] _bSave 是否写入
     * @return 无
     * @note 保存或放弃围栏语言编辑
     */
    void FinishLanguage(bool _bSave)
    { // 开始处理
        if (m_pLanguage.isNull()) ///< 防止失焦重入
        { // 开始处理
            return; ///< 当前没有编辑
        } // 结束当前作用域
        auto *pInput=m_pLanguage.data(); ///< 取得临时控件
        m_pLanguage.clear(); ///< 先解除事件关联
        QString strValue=pInput->text().simplified().section(' ',0,0); ///< 只替换名称
        pInput->hide(); ///< 清理浮层
        pInput->deleteLater(); ///< 等待事件结束回收
        if (_bSave&&!m_objLabel.isNull()&&strValue!=m_objLabel.selectedText()) ///< 确认实际修改
        { // 开始处理
            m_objLabel.insertText(strValue); ///< 单步可撤销
        } // 结束当前作用域
        m_objLabel=QTextCursor(); ///< 不再跟踪该范围
    } // 结束当前作用域

    /**
     * @brief 拦截语言框的取消和确认
     * @param [IN] _pObject 事件源
     * @param [IN,OUT] _pEvent 当前事件
     * @return 事件是否消费
     * @note 拦截语言框的取消和确认
     */
    bool eventFilter(QObject *_pObject,QEvent *_pEvent) override
    { // 开始处理
        if (_pObject==m_pLanguage.data()&&_pEvent->type()==QEvent::KeyPress) ///< 只处理悬浮框按键
        { // 开始处理
            auto *pKey=static_cast<QKeyEvent*>(_pEvent); ///< 事件类型已检查
            if (pKey->key()==Qt::Key_Escape||pKey->key()==Qt::Key_Return||pKey->key()==Qt::Key_Enter) ///< 退出编辑
            { // 开始处理
                FinishLanguage(pKey->key()!=Qt::Key_Escape); ///< 回车应用，取消放弃
                setFocus(); ///< 返回正文
                return true; ///< 不再插入回车
            } // 结束当前作用域
        } // 结束当前作用域
        return QTextEdit::eventFilter(_pObject,_pEvent); ///< 其他交给基类
    } // 结束当前作用域

    /**
     * @brief 初始化纯文本编辑器
     * @param [IN,OUT] _objTheme 当前主题
     * @param [IN] _pParent 父窗口
     * @return 无
     * @note 初始化纯文本编辑器
     */
    Paper(Theme &_objTheme,QWidget *_pParent):QTextEdit(_pParent) ///< 由主窗口接管
    { // 开始处理
        setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
        setAcceptRichText(false); ///< 粘贴仅取原文
        setAttribute(Qt::WA_InputMethodEnabled,true); ///< 原生输入法
        setFrameStyle(QFrame::NoFrame); ///< 简洁纸面
        setTabStopDistance(48); ///< 制表符宽度
        document()->setDocumentMargin(12); ///< 内部留白
        m_pSyntax=new Markdown(document(),_objTheme);
        // 撤销或重做可能恢复修改设置之前的段落格式，只校正受影响的范围。
        connect(document(),&QTextDocument::contentsChange,this,[this](int position,int,int added){
            if (document()->isLayoutEnabled()&&added>0) {
                setDisplaySpacing(document(),m_pSyntax->sizes[8],position,added);
            }
        }); ///< 语法层与撤销分离
        connect(verticalScrollBar(),&QScrollBar::valueChanged,this,[this]() ///< 滚动后避免浮层脱离代码块
        { // 开始处理
            FinishLanguage(true); ///< 应用当前编辑
        }); // 结束当前作用域
        connect(this,&QTextEdit::cursorPositionChanged,this,&Paper::TrackCaret); ///< 只重排切换的两行
    } // 结束当前作用域

    void commitPendingInput() {
        if (m_bComposing||m_pLanguage) {
            QGuiApplication::inputMethod()->commit();
        }
        FinishLanguage(true);
    }

    void setPageInset(int pixels) {
        if (viewportMargins().left()!=pixels) {
            setViewportMargins(pixels,0,pixels,0);
        }
    }

    void loadNote(const QString &text,bool source,bool literal) {
        // 先设首段格式，随后插入的段落继承行距。避免载入长文后再遍历格式化一次。
        auto doc=document();
        doc->setLayoutEnabled(false);
        doc->setUndoRedoEnabled(false);
        m_pSyntax->m_bPlain=source;
        m_pSyntax->m_bLiteral=literal;
        m_pSyntax->m_nCaret=0;
        m_pSyntax->m_nOffset=0;
        doc->clear();
        QTextCursor cursor(doc);
        QTextBlockFormat spacing;
        spacing.setLineHeight(m_pSyntax->sizes[8],QTextBlockFormat::ProportionalHeight);
        cursor.setBlockFormat(spacing);
        cursor.insertText(text);
        cursor.movePosition(QTextCursor::Start);
        setTextCursor(cursor);
        setEditorFont(source);
        doc->setUndoRedoEnabled(true);
        doc->setLayoutEnabled(true);
        doc->setModified(false);
        verticalScrollBar()->setValue(0);
        viewport()->update();
    }

    void setEditorFont(bool source) {
        QFont font(source?"Consolas":"Microsoft YaHei UI");
        font.setPointSizeF(m_pSyntax->sizes[source?6:7]);
        if (font!=document()->defaultFont()) {
            document()->setDefaultFont(font);
        }
    }

    void applyLeading() {
        const auto scroll=verticalScrollBar()->value();
        setDisplaySpacing(document(),m_pSyntax->sizes[8],0,document()->characterCount());
        verticalScrollBar()->setValue(scroll);
    }

    /**
     * @brief 应用源码或排版模式
     * @param [IN] _bPlain 是否显示纯源码
     * @param [IN] _bLiteral 是否完整保留标记
     * @return 无
     * @note 应用源码或排版模式
     */
    void Mode(bool _bPlain,bool _bLiteral)
    { // 开始处理
        m_pSyntax->m_bPlain=_bPlain; ///< 控制语法
        m_pSyntax->m_bLiteral=_bLiteral; ///< 控制折叠
        setEditorFont(_bPlain);
        m_pSyntax->m_nOffset=textCursor().positionInBlock(); ///< 记录行内位置
        m_pSyntax->m_nCaret=textCursor().blockNumber(); ///< 设置活动行
        m_pSyntax->rehighlight(); ///< 一次完整刷新
        viewport()->update(); ///< 更新覆盖层
    } // 结束当前作用域

    /**
     * @brief 跟随光标展开 Markdown
     * @return 无
     * @note 跟随光标展开 Markdown
     */
    void TrackCaret()
    { // 开始处理
        if (m_bComposing||m_pSyntax->m_bPlain) ///< 组字期间不动布局
        { // 开始处理
            return; ///< 交给输入法
        } // 结束当前作用域
        const int c_nLine=textCursor().blockNumber(); ///< 当前行号
        const int c_nOld=m_pSyntax->m_nCaret; ///< 原活动行
        const int c_nOffset=textCursor().positionInBlock(); ///< 最新光标
        const int c_nPrevious=m_pSyntax->m_nOffset; ///< 上次位置
        m_pSyntax->m_nOffset=c_nOffset; ///< 同步高亮器
        if (c_nLine==c_nOld) ///< 同行移动
        { // 开始处理
            const auto c_objLine=textCursor().block(); ///< 当前段落
            static const QRegularExpression s_reMarker(R"([\x60*_~\[])"); ///< 仅检查语法边界
            if (!m_pSyntax->m_bLiteral&&c_nOffset!=c_nPrevious&&c_objLine.userState()==0&&c_objLine.length()<=4097&&s_reMarker.match(c_objLine.text()).hasMatch()) ///< 仅标记行刷新
            { // 开始处理
                m_pSyntax->rehighlightBlock(c_objLine); ///< 不改变原生选区
            } // 结束当前作用域
            return; ///< 普通行直接返回
        } // 结束当前作用域
        m_pSyntax->m_nCaret=c_nLine; ///< 记录新行
        auto objOld=document()->findBlockByNumber(c_nOld); ///< 旧段落可能已删除
        if (objOld.isValid()) ///< 可安全重新折叠
        { // 开始处理
            if (objOld.previous().text().trimmed().startsWith('|')) ///< 分隔行变化可能影响表头
            { // 开始处理
                m_pSyntax->rehighlightBlock(objOld.previous()); ///< 局部回看一行
            } // 结束当前作用域
            if (objOld.userState()<=0||IsHeader(objOld)) {
                m_pSyntax->rehighlightBlock(objOld);
            } ///< 更新旧段落
        } // 结束当前作用域
        const auto current=textCursor().block();
        if (current.userState()<=0||IsHeader(current)) {
            m_pSyntax->rehighlightBlock(current);
        } ///< 显示当前标记
    } // 结束当前作用域

    /**
     * @brief 统计用户实际输入的非空白字符
     * @param [IN] _strText 已提交的内容
     * @return 无
     * @note 统计用户实际输入的非空白字符
     */
    void Credit(const QString &_strText)
    { // 开始处理
        int nCount=0; ///< 以 Unicode 字符计数
        const auto c_lstCodes=_strText.toUcs4(); ///< 避免代理对重复
        for (auto uCode:c_lstCodes) ///< 遍历字符
        { // 开始处理
            if (QChar::isPrint(uCode)&&!QChar::isSpace(uCode)) ///< 排除控制字符
            { // 开始处理
                ++nCount; ///< 仅统计有效字符
            } // 结束当前作用域
        } // 结束当前作用域
        if (nCount>0&&m_fnTyped) ///< 存在订阅者
        { // 开始处理
            m_fnTyped(nCount); ///< 更新经验
        } // 结束当前作用域
    } // 结束当前作用域

    /**
     * @brief 使用输入法最终提交串
     * @param [IN,OUT] _pEvent 输入事件
     * @return 无
     * @note 使用输入法最终提交串
     */
    void inputMethodEvent(QInputMethodEvent *_pEvent) override
    { // 开始处理
        m_bComposing=true; ///< 屏蔽组合期间的布局请求
        const QString c_strCommit=_pEvent->commitString(); ///< 最终文本
        QTextEdit::inputMethodEvent(_pEvent); ///< 由 Qt 处理原生候选和替换
        m_bComposing=!_pEvent->preeditString().isEmpty(); ///< 允许连续组词
        if (!isReadOnly()) ///< 可编辑
        { // 开始处理
            Credit(c_strCommit); ///< 预编辑不计
        } // 结束当前作用域
        if (!m_bComposing) ///< 输入完成
        { // 开始处理
            TrackCaret();
            if (afterComposition) {
                afterComposition();
            }
        } // 结束当前作用域
    } // 结束当前作用域

    /**
     * @brief 统计键盘直接输入
     * @param [IN,OUT] _pEvent 按键
     * @return 无
     * @note 统计键盘直接输入
     */
    void keyPressEvent(QKeyEvent *_pEvent) override
    { // 开始处理
        const bool c_bTyping=!m_bComposing&&!isReadOnly()&&!_pEvent->matches(QKeySequence::Paste)&&!(_pEvent->modifiers()&(Qt::ControlModifier|Qt::AltModifier|Qt::MetaModifier)); ///< 避免粘贴与快捷键
        const int c_nRevision=document()->revision(); ///< 记录实际写入
        QTextEdit::keyPressEvent(_pEvent); ///< 先交给编辑器
        if (c_bTyping&&document()->revision()!=c_nRevision) ///< 内容有变化
        { // 开始处理
            Credit(_pEvent->text()); ///< 英文与直接输入
        } // 结束当前作用域
    } // 结束当前作用域

    /**
     * @brief 点击任务框或语言标签
     * @param [IN,OUT] _pEvent 鼠标事件
     * @return 无
     * @note 点击任务框或语言标签
     */
    void mousePressEvent(QMouseEvent *_pEvent) override
    { // 开始处理
        const QPoint c_ptMouse=_pEvent->position().toPoint(); ///< 视口坐标
        auto objCursor=cursorForPosition(c_ptMouse); ///< 目标行
        const auto c_objBlock=objCursor.block(); ///< 原文位置
        const QString c_strLine=c_objBlock.text(); ///< 当前段落
        if (_pEvent->button()==Qt::LeftButton&&!m_bComposing&&!m_pSyntax->m_bPlain&&!isReadOnly()) ///< 允许编辑
        { // 开始处理
            static const QRegularExpression s_reTask(R"(^\s*[-+*]\s+\[([ xX])\])"); ///< 检查清单
            auto objTask=s_reTask.match(c_strLine); ///< 找到开关
            if (objTask.hasMatch()&&c_ptMouse.x()<41&&c_objBlock.userState()<=0) ///< 任务框命中
            { // 开始处理
                objCursor.setPosition(c_objBlock.position()+objTask.capturedStart(1)); ///< 定位标记
                objCursor.movePosition(QTextCursor::Right,QTextCursor::KeepAnchor); ///< 选择一个字符
                objCursor.insertText(objTask.captured(1)==" "?"x":" "); ///< 翻转完成状态
                return; ///< 光标保持原位
            } // 结束当前作用域
            if (IsHeader(c_objBlock)&&c_ptMouse.x()<105) ///< 命中代码标签
            { // 开始处理
                static const QRegularExpression s_reMark("^(\\s*(?:~{3,}|\\x60{3,})\\s*)(\\S*)"); ///< 语言名称范围
                auto objMark=s_reMark.match(c_strLine); ///< 保留原有围栏与额外参数
                if (objMark.hasMatch()) ///< 只编辑合法标签
                { // 开始处理
                    FinishLanguage(true); ///< 结束可能的旧编辑
                    m_objLabel=objCursor; ///< 保存文档位置
                    m_objLabel.setPosition(c_objBlock.position()+objMark.capturedStart(2)); ///< 语言起点
                    m_objLabel.setPosition(c_objBlock.position()+objMark.capturedEnd(2),QTextCursor::KeepAnchor); ///< 选中名称
                    m_pLanguage=new QLineEdit(objMark.captured(2),viewport()); ///< 视口托管
                    m_pLanguage->setObjectName("codeLanguage"); ///< 便于验收定位
                    m_pLanguage->setMaxLength(64); ///< 限制标签宽度
                    m_pLanguage->setPlaceholderText("语言"); ///< 空名称提示
                    m_pLanguage->setGeometry(12,qMax(0,cursorRect(objCursor).top()-2),145,29); ///< 就地覆盖标签
                    m_pLanguage->installEventFilter(this); ///< 回车和取消
                    connect(m_pLanguage.data(),&QLineEdit::editingFinished,this,[this]() ///< 失焦提交
                    { // 开始处理
                        FinishLanguage(true); ///< 保留用户修改
                    }); // 结束当前作用域
                    m_pLanguage->show(); ///< 显示输入框
                    m_pLanguage->setFocus(); ///< 接收输入
                    m_pLanguage->selectAll(); ///< 可直接覆盖
                } // 结束当前作用域
                return; ///< 不移动正文
            } // 结束当前作用域
        } // 结束当前作用域
        QTextEdit::mousePressEvent(_pEvent); ///< 其他点击照常处理
    } // 结束当前作用域

    /**
     * @brief 判断围栏首行
     * @param [IN] _objBlock 段落
     * @return 是否是代码块标题
     * @note 判断围栏首行
     */
    static bool IsHeader(const QTextBlock &_objBlock)
    { // 开始处理
        return _objBlock.userState()>0&&_objBlock.previous().userState()<=0; ///< 由语法状态判定
    } // 结束当前作用域

    /**
     * @brief 绘制清单、图片、表格与代码区
     * @param [IN,OUT] _pEvent 局部更新范围
     * @return 无
     * @note 绘制清单、图片、表格与代码区
     */
    bool foldedFence(const QTextBlock &block) const {
        const auto selection=textCursor();
        const bool selected=selection.hasSelection()&&selection.selectionStart()<block.position()+block.length()&&
                            selection.selectionEnd()>block.position();
        return !selected&&!m_pSyntax->m_bLiteral&&block.blockNumber()!=m_pSyntax->m_nCaret;
    }

    // 先铺整块底色，之后让 QTextEdit 负责文字、选区和输入法候选区域。
    // 逐行在文字上补色会遮住光标，在非整数 DPI 下也容易出现横缝。
    void paintCodeBackground(QPaintEvent *event,const QTextBlock &first,int offset) {
        QPainter painter(viewport());
        painter.setClipRegion(event->region());
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(m_pSyntax->m_objTheme.m_clrShade);
        auto layout=document()->documentLayout();
        int start=0;
        bool painting=false;
        const int bottom=event->rect().bottom()+1;
        auto finish=[&](int end) {
            if (end>start) {
                painter.drawRoundedRect(QRect(0,start,viewport()->width(),end-start),9,9);
            }
            painting=false;
        };
        for (auto block=first;block.isValid();block=block.next()) {
            const auto bounds=layout->blockBoundingRect(block).translated(0,-offset);
            if (bounds.top()>=bottom) {
                break;
            }
            if (block.userState()<=0&&block.previous().userState()<=0) {
                continue;
            }
            if (!painting) {
                start=IsHeader(block)?qFloor(foldedFence(block)?bounds.center().y():bounds.top()):qFloor(bounds.top())-10;
                painting=true;
            }
            if (block.userState()<=0||!block.next().isValid()) {
                finish(qCeil(bounds.bottom()));
            }
        }
        if (painting) {
            finish(bottom+10);
        }
    }

    void paintEvent(QPaintEvent *_pEvent) override
    {
        if (m_pSyntax->m_bPlain) {
            QTextEdit::paintEvent(_pEvent);
            return;
        }
        const int c_nTop=verticalScrollBar()->value();
        auto first=cursorForPosition(QPoint(1,_pEvent->rect().top())).block();
        if (first.previous().isValid()) {
            first=first.previous();
        }
        paintCodeBackground(_pEvent,first,c_nTop);
        QTextEdit::paintEvent(_pEvent);
        QPainter objPen(viewport()); ///< Qt 双缓冲
        objPen.setRenderHint(QPainter::Antialiasing); ///< 平滑勾选框与圆角
        objPen.setClipRegion(_pEvent->region()); ///< 只更新脏区域
        const auto &objTheme=m_pSyntax->m_objTheme; ///< 共享主题
        auto *pLayout=document()->documentLayout();
        for (auto objBlock=first;objBlock.isValid();objBlock=objBlock.next()) {
            const QRect rcLine=pLayout->blockBoundingRect(objBlock).translated(0,-c_nTop).toAlignedRect();
            if (rcLine.top()>_pEvent->rect().bottom()) {
                break;
            }
            if (!rcLine.intersects(_pEvent->rect())) ///< 未受影响
            { // 开始处理
                continue; ///< 跳过
            } // 结束当前作用域
            const QString c_strLine=objBlock.text().trimmed(); ///< 原始行
            const bool c_bFold=!m_pSyntax->m_bLiteral&&objBlock.blockNumber()!=m_pSyntax->m_nCaret; ///< 非编辑状态
            objPen.setPen(objTheme.m_clrAccent); ///< 默认强调色
            if (objBlock.userState()>0||objBlock.previous().userState()>0) ///< 围栏区域
            { // 开始处理
                if (IsHeader(objBlock)&&foldedFence(objBlock)) {
                    objPen.save();
                    QString c_strLang=c_strLine.mid(objBlock.userState()/2).simplified().section(' ',0,0); ///< 提取语言
                    if (c_strLang.isEmpty()) {
                        c_strLang="代码";
                    }
                    auto objFont=objPen.font(); ///< 使用界面字体
                    objFont.setBold(true); ///< 加粗标签
                    objPen.setFont(objFont); ///< 应用字号
                    const int c_nTabWidth=qBound(46,objPen.fontMetrics().horizontalAdvance(c_strLang)+18,93); ///< 限制在点击区域
                    QRect rcTab(12,rcLine.y(),c_nTabWidth,rcLine.height()); ///< 与代码左边对齐
                    objPen.setPen(objTheme.m_clrMuted); ///< 主题边框
                    objPen.setBrush(objTheme.m_clrPanel); ///< 标签底色
                    objPen.drawRoundedRect(rcTab.adjusted(1,1,-1,-1),6,6); ///< 原版圆角
                    objPen.setPen(objTheme.m_clrAccent); ///< 强调色文字
                    objPen.drawText(rcTab,Qt::AlignCenter,objPen.fontMetrics().elidedText(c_strLang,Qt::ElideRight,c_nTabWidth-8)); ///< 超长语言省略
                    objPen.restore();
                }
                continue;
            }
            if (!c_bFold) ///< 保留源码
            { // 开始处理
                continue; ///< 当前行可直接编辑
            } // 结束当前作用域
            static const QRegularExpression s_reItem(R"(^[-+*]\s+\[([ xX])\](?:\s|$))"); ///< 待办
            const auto c_objTask=s_reItem.match(c_strLine); ///< 查找清单
            if (c_objTask.hasMatch()) ///< 方框
            { // 开始处理
                const QRect c_rcBox(15,rcLine.center().y()-7,14,14); ///< 与文字居中
                objPen.setBrush(c_objTask.captured(1)==" "?objTheme.m_clrPaper:objTheme.m_clrAccent); ///< 完成填充
                objPen.drawRoundedRect(c_rcBox,2,2); ///< 边缘
                if (c_objTask.captured(1)!=" ") ///< 完成
                { // 开始处理
                    objPen.setPen(QPen(objTheme.m_clrPaper,2)); ///< 对比色
                    objPen.drawLine(c_rcBox.topLeft()+QPoint(3,7),c_rcBox.topLeft()+QPoint(6,10)); ///< 左钩
                    objPen.drawLine(c_rcBox.topLeft()+QPoint(6,10),c_rcBox.topLeft()+QPoint(12,4)); ///< 右钩
                } // 结束当前作用域
            } // 结束当前作用域
            else if (c_strLine.startsWith("> ")) ///< 引用条
            { // 开始处理
                objPen.fillRect(6,rcLine.y(),3,rcLine.height(),objTheme.m_clrAccent); ///< 强调引用
            } // 结束当前作用域
            else if (c_strLine.startsWith("![")&&c_strLine.endsWith(')')) ///< 图片预览
            { // 开始处理
                QString strLink=c_strLine.section("](",1); ///< 取地址
                strLink.chop(1); ///< 去掉圆括号
                auto *pImage=m_pSyntax->Preview(strLink); ///< 缩略图
                if (pImage!=nullptr) ///< 读取成功
                { // 开始处理
                    auto szImage=pImage->size().boundedTo(rcLine.size()); ///< 限制边界
                    szImage=pImage->size().scaled(szImage,Qt::KeepAspectRatio); ///< 等比显示
                    objPen.drawImage(QRect(rcLine.topLeft(),szImage),*pImage); ///< 原生图片
                } // 结束当前作用域
            } // 结束当前作用域
            else if (auto *pTable=dynamic_cast<Markdown::TableRow*>(objBlock.userData())) ///< 表格绘制
            { // 开始处理
                if (pTable->m_bSeparator) ///< 只画分隔线
                { // 开始处理
                    objPen.fillRect(rcLine,objTheme.m_clrMuted); ///< 不再显示原始横杠
                    continue; ///< 下一行
                } // 结束当前作用域
                const auto c_lstCells=c_strLine.mid(1,c_strLine.size()-2).split('|'); ///< 保留空单元格
                int nWidth=rcLine.width()/qMax(1,int(c_lstCells.size())); ///< 均分
                for (int nCol=0;nCol<c_lstCells.size();++nCol) ///< 表格列
                { // 开始处理
                    QRect rcCell(rcLine.left()+nCol*nWidth,rcLine.top(),nWidth,rcLine.height()); ///< 当前单元格
                    objPen.setBrush(pTable->m_bHeader?objTheme.m_clrPanel:objTheme.m_clrPaper); ///< 区分表头
                    objPen.setPen(objTheme.m_clrMuted); ///< 边线
                    objPen.drawRect(rcCell); ///< 外框
                    objPen.setPen(objTheme.m_clrInk); ///< 字色
                    objPen.drawText(rcCell.adjusted(7,0,-7,0),Qt::AlignVCenter|pTable->m_lstAlign.value(nCol,Qt::AlignLeft),objPen.fontMetrics().elidedText(c_lstCells[nCol].trimmed(),Qt::ElideRight,qMax(1,nWidth-14))); ///< 单元格文本
                } // 结束当前作用域
            } // 结束当前作用域
        } // 结束当前作用域
    } // 结束当前作用域
}; // 结束当前作用域
#endif // _PINENOTE_PAPER_H_
