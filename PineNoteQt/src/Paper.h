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
#include "TableEditing.h"
#include "SourceLayout.h"
#include <QtGui/private/qtextdocumentlayout_p.h>
#include <QScopedValueRollback>

class Paper : public QTextEdit ///< 原生文本编辑和输入法
{ // 开始处理
public: ///< 由主窗体协调
    Markdown *m_pSyntax=nullptr; ///< 由文档托管
    std::function<void(int)> m_fnTyped; ///< 提交字符通知
    std::function<void()> afterComposition;
    bool event(QEvent *event) override {
        if (event->type()==QEvent::ShortcutOverride&&m_bComposing) {
            event->accept();
            return true;
        }
        return QTextEdit::event(event);
    }

    bool updatingFormats=false;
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
            if (!updatingFormats&&document()->isLayoutEnabled()&&added>0) {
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

    void selectLayout(bool source) {
        auto doc=document();
        const bool large=source&&doc->blockCount()>=1200&&!isReadOnly();
        if (large==(dynamic_cast<SourceLayout*>(doc->documentLayout())!=nullptr)) {
            return;
        }
        // 更换布局会通知整篇内容变化，文档、选择及撤销记录仍然沿用原来的对象。
        const QScopedValueRollback<bool> formatting(updatingFormats,true);
        const int caret=cursorWidth();
        if (large) {
            doc->setDocumentLayout(new SourceLayout(doc));
        } else {
            doc->setDocumentLayout(new QTextDocumentLayout(doc));
        }
        setCursorWidth(caret);
    }

    void loadNote(const QString &text,bool source,bool literal) {
        // 先设首段格式，随后插入的段落继承行距。避免载入长文后再遍历格式化一次。
        auto doc=document();
        doc->setLayoutEnabled(false);
        doc->setUndoRedoEnabled(false);
        m_pSyntax->m_bPlain=source;
        m_pSyntax->m_bLiteral=literal;
        // 只读样文与导出稿没有编辑行，首段从第一次高亮起就应折叠。
        m_pSyntax->m_nCaret=isReadOnly()?-1:0;
        m_pSyntax->m_nOffset=0;
        doc->clear();
        m_pSyntax->emptyCodeLines.clear();
        QTextCursor cursor(doc);
        QTextBlockFormat spacing;
        spacing.setLineHeight(m_pSyntax->sizes[8],QTextBlockFormat::ProportionalHeight);
        cursor.setBlockFormat(spacing);
        cursor.insertText(text);
        cursor.movePosition(QTextCursor::Start);
        setTextCursor(cursor);
        setEditorFont(source);
        selectLayout(source);
        doc->setUndoRedoEnabled(true);
        doc->setLayoutEnabled(true);
        doc->setModified(false);
        verticalScrollBar()->setValue(0);
        viewport()->update();
    }

    void changeEvent(QEvent *event) override {
        if (m_pSyntax&&(event->type()==QEvent::FontChange||event->type()==QEvent::ApplicationFontChange)) {
            // QTextEdit 默认会把工具栏等控件的界面字体写入文档，首次显示和换肤时都要保留正文排版。
            QAbstractScrollArea::changeEvent(event);
            return;
        }
        QTextEdit::changeEvent(event);
    }

    void setEditorFont(bool source) {
        const auto font=m_pSyntax->faces.font(m_pSyntax->sizes[source?6:7],source);
        if (font!=document()->defaultFont()) {
            relayout([this,&font] {
                document()->setDefaultFont(font);
            });
        }
    }

    struct ReadingPosition {
        QTextCursor first;
        int top;
        bool atStart;
        bool atEnd;
    };
    ReadingPosition readingPosition() const {
        const auto bar=verticalScrollBar();
        const auto visible=cursorForPosition(QPoint(1,1));
        return {visible,cursorRect(visible).top(),bar->value()==0,bar->value()==bar->maximum()};
    }
    void restoreReadingPosition(const ReadingPosition &ref) {
        auto bar=verticalScrollBar();
        if (ref.atStart) {
            bar->setValue(0);
        } else if (ref.atEnd) {
            document()->documentLayout()->documentSize();
            bar->setValue(bar->maximum());
        } else if (!ref.first.isNull()&&ref.first.document()==document()) {
            // 行距或字体变化后，按原先可见的字符定位，滚动条的旧像素值已经不再对应原文。
            const int target=bar->value()+cursorRect(ref.first).top()-ref.top;
            if (target>bar->maximum()) {
                document()->documentLayout()->documentSize();
            }
            bar->setValue(target);
        }
    }

    void relayout(const std::function<void()> &apply) {
        auto doc=document();
        if (!doc->isLayoutEnabled()) {
            apply();
            return;
        }
        const auto location=readingPosition();
        const bool painting=updatesEnabled();
        if (painting) {
            setUpdatesEnabled(false);
        }
        // 批量更新字号、行距和高亮。逐段修改时不必反复排版下方的整篇文档。
        doc->setLayoutEnabled(false);
        apply();
        doc->setLayoutEnabled(true);
        restoreReadingPosition(location);
        if (painting) {
            setUpdatesEnabled(true);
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
        // 源码只用代码字体和行距。其他排版值保留到切回高亮时再应用。
        if (_bPlain&&m_pSyntax->m_bPlain) {
            m_pSyntax->m_bLiteral=_bLiteral;
            setEditorFont(true);
            return;
        }
        relayout([this,_bPlain,_bLiteral] {
            m_pSyntax->m_bPlain=_bPlain;
            m_pSyntax->m_bLiteral=_bLiteral;
            setEditorFont(_bPlain);
            m_pSyntax->m_nOffset=textCursor().positionInBlock();
            m_pSyntax->m_nCaret=isReadOnly()?-1:textCursor().blockNumber();
            selectLayout(_bPlain);
            const QScopedValueRollback<bool> formatting(updatingFormats,true);
            m_pSyntax->rehighlight();
        });
    } // 结束当前作用域

    /**
     * @brief 跟随光标展开 Markdown
     * @return 无
     * @note 跟随光标展开 Markdown
     */
    void TrackCaret()
    { // 开始处理
        if (m_bComposing||m_pSyntax->m_bPlain||isReadOnly()) ///< 组字期间不动布局
        { // 开始处理
            return; ///< 交给输入法
        } // 结束当前作用域
        const auto cursor=textCursor();
        const auto current=cursor.block();
        const int line=current.blockNumber();
        const int previous=m_pSyntax->m_nCaret;
        const int offset=cursor.positionInBlock();
        const int oldOffset=m_pSyntax->m_nOffset;
        m_pSyntax->m_nOffset=offset;
        m_pSyntax->m_nCaret=line;
        if (m_pSyntax->m_bLiteral) {
            return;
        }
        // 只切换 Markdown 标记的显示状态，不能把光标移动当成一次用户编辑。
        const QScopedValueRollback<bool> formatting(updatingFormats,true);
        if (line==previous) {
            if (offset!=oldOffset&&current.userState()==0&&current.length()<=4097&&
                !m_pSyntax->sameInlineRegion(current,offset)&&mayHaveInlineMarkup(current.text())) {
                m_pSyntax->rehighlightBlock(current);
            }
            return;
        }
        auto refresh=[this](const QTextBlock &block) {
            if (!block.isValid()) {
                return;
            }
            if (block.userState()>0&&!IsHeader(block)) {
                return;
            }
            if (!block.userState()&&block.previous().userState()<=0) {
                if (block.length()>4097) {
                    return;
                }
                const auto text=block.text();
                if (!mayHaveInlineMarkup(text)&&!text.startsWith("> ")&&!QStringView(text).trimmed().startsWith('#')) {
                    return;
                }
            }
            m_pSyntax->rehighlightBlock(block);
        };
        auto old=document()->findBlockByNumber(previous);
        const auto above=old.isValid()?old.previous():QTextBlock();
        if (above.isValid()&&above.length()<=4097&&above.text().trimmed().startsWith('|')) {
            m_pSyntax->rehighlightBlock(above);
        }
        refresh(old);
        refresh(current);
    }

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

    bool plainPreedit(const QInputMethodEvent &event) const {
        if (isReadOnly()||m_pLanguage||(!m_bComposing&&event.preeditString().isEmpty())||
            !event.commitString().isEmpty()||event.replacementStart()||event.replacementLength()) {
            return false;
        }
        const auto cursor=textCursor();
        if (cursor.hasSelection()||!cursor.block().isValid()) {
            return false;
        }
        for (const auto &attribute:event.attributes()) {
            if (attribute.type!=QInputMethodEvent::Cursor&&attribute.type!=QInputMethodEvent::TextFormat) {
                return false;
            }
        }
        // 原生预编辑会替换当前行的附加格式。已有高亮、图表或清单时仍交给完整高亮流程。
        const auto block=cursor.block();
        if (block.userData()||block.userState()>0||block.previous().userState()>0) {
            return false;
        }
        const auto layout=block.layout();
        const int start=layout->preeditAreaPosition();
        const int end=start+int(layout->preeditAreaText().size());
        const auto ranges=layout->formats();
        for (const auto &span:ranges) {
            if (start<0||span.start<start||span.start+span.length>end) {
                return false;
            }
        }
        return true;
    }

    /**
     * @brief 使用输入法最终提交串
     * @param [IN,OUT] _pEvent 输入事件
     * @return 无
     * @note 使用输入法最终提交串
     */
    void inputMethodEvent(QInputMethodEvent *_pEvent) override
    { // 开始处理
        const bool preeditOnly=plainPreedit(*_pEvent);
        m_bComposing=true;
        const auto c_strCommit=_pEvent->commitString();
        if (preeditOnly) {
            // 文本没有改变。仅略过文档内容通知，不屏蔽布局和输入法自身的换行、滚动或候选框更新。
            const QSignalBlocker blocker(document());
            QTextEdit::inputMethodEvent(_pEvent);
        } else {
            QTextEdit::inputMethodEvent(_pEvent);
        }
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
    {
        if (!m_bComposing&&!isReadOnly()&&TableEditing::navigate(*this,_pEvent)) {
            _pEvent->accept();
            return;
        } // 开始处理
        const bool c_bTyping=!m_bComposing&&!isReadOnly()&&!_pEvent->matches(QKeySequence::Paste)&&!(_pEvent->modifiers()&(Qt::ControlModifier|Qt::AltModifier|Qt::MetaModifier)); ///< 避免粘贴与快捷键
        if (c_bTyping&&!_pEvent->text().isEmpty()) {
            m_pSyntax->emptyCodeLines.prepareTyping(*this);
        }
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
        if (_pEvent->button()==Qt::LeftButton&&!m_bComposing&&!m_pSyntax->m_bPlain&&!isReadOnly()) ///< 允许编辑
        { // 开始处理
            auto table=TableEditing::row(c_objBlock);
            if (table&&!table->m_bSeparator&&!m_pSyntax->m_bLiteral&&
                m_pSyntax->m_nCaret!=c_objBlock.blockNumber()&&_pEvent->modifiers()==Qt::NoModifier) {
                const auto rect=document()->documentLayout()->blockBoundingRect(c_objBlock).toAlignedRect();
                const int columns=table->m_lstAlign.size();
                const int x=c_ptMouse.x()-rect.left();
                if (columns&&x>=0&&x<rect.width()&&
                    TableEditing::selectCell(*this,c_objBlock,((x+1)*columns-1)/rect.width())) {
                    return;
                }
            }
            auto task=dynamic_cast<const Markdown::Decoration*>(c_objBlock.userData());
            if (task&&task->checkPosition>=0&&!m_pSyntax->m_bLiteral&&
                c_objBlock.blockNumber()!=m_pSyntax->m_nCaret&&_pEvent->modifiers()==Qt::NoModifier) {
                const auto line=document()->documentLayout()->blockBoundingRect(c_objBlock)
                                    .translated(0,-verticalScrollBar()->value()).toAlignedRect();
                if (checkRect(c_objBlock,line).adjusted(-4,-4,4,4).contains(c_ptMouse)) {
                    objCursor.setPosition(c_objBlock.position()+task->checkPosition);
                    objCursor.movePosition(QTextCursor::Right,QTextCursor::KeepAnchor);
                    objCursor.insertText(task->kind==Markdown::Decoration::Task?"x":" ");
                    return;
                }
            }
            if (IsHeader(c_objBlock)&&!m_pSyntax->m_bLiteral&&badgeRect(c_objBlock).contains(c_ptMouse)) ///< 命中代码标签
            { // 开始处理
                static const QRegularExpression s_reMark("^(\\s*(?:~{3,}|\\x60{3,})\\s*)(\\S*)"); ///< 语言名称范围
                const auto c_strLine=c_objBlock.text();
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
                    const auto label=badgeRect(c_objBlock);
                    const int width=qMin(viewport()->width()-label.x()-4,qMax(158,label.width()+24));
                    const int top=qMax(0,label.center().y()-13);
                    m_pLanguage->setGeometry(label.x(),top,width,27);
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
    static QString languageName(const QTextBlock &block) {
        auto name=block.text().trimmed().mid(block.userState()/2).simplified().section(' ',0,0);
        return name.isEmpty()?QStringLiteral("代码"):name;
    }
    QFont badgeFont() const {
        QFont font(DesktopPlatform::defaults().textFont,10,QFont::DemiBold);
        return font;
    }
    // 绘制、鼠标命中与编辑框共享同一矩形。标签横跨底色上沿，不再撑满整行。
    // 鼠标命中与绘制共用第一行的实际位置，多行清单也不会把勾选框放到段落中间。
    static QRect checkRect(const QTextBlock &block,const QRect &bounds) {
        auto mark=dynamic_cast<const Markdown::Decoration*>(block.userData());
        if (!mark||mark->checkPosition<0||!block.layout()->lineCount()) {
            return {};
        }
        const auto first=block.layout()->lineAt(0);
        const auto size=qBound(12,qRound(first.height()*0.56),24);
        const int left=bounds.left()+qRound(first.cursorToX(mark->bullet))+3;
        const int top=bounds.top()+qRound(first.y()+(first.height()-size)/2);
        return {left,top,size,size};
    }
    QRect badgeRect(const QTextBlock &block) const {
        const auto bounds=document()->documentLayout()->blockBoundingRect(block).translated(0,-verticalScrollBar()->value());
        return badgeRect(bounds,languageName(block));
    }
    QRect badgeRect(const QRectF &line,const QString &name) const {
        const QFontMetrics metrics(badgeFont());
        const int width=qMin(viewport()->width()-28,qBound(50,metrics.horizontalAdvance(name)+20,180));
        const int height=qMin(qFloor(line.height()),metrics.height()+4);
        return QRect(14,qRound(line.center().y()-height/2.0),width,height);
    }

    bool foldedFence(const QTextBlock &block) const {
        const auto selection=textCursor();
        const bool selected=selection.hasSelection()&&selection.selectionStart()<block.position()+block.length()&&
                            selection.selectionEnd()>block.position();
        return !selected&&!m_pSyntax->m_bLiteral&&block.blockNumber()!=m_pSyntax->m_nCaret;
    }

    // 先铺整块底色，之后让 QTextEdit 负责文字、选区和输入法候选区域。
    // 逐行在文字上补色会遮住光标，在非整数 DPI 下也容易出现横缝。
    struct Overlay {
        QTextBlock block;
        QRectF bounds;
    };
    QList<Overlay> paintCodeBackground(QPaintEvent *event,const QTextBlock &first,int offset) {
        QList<Overlay> overlays;
        QPainter painter;
        auto layout=document()->documentLayout();
        int start=0;
        bool painting=false;
        const int bottom=event->rect().bottom()+1;
        auto finish=[&](int end) {
            if (end>start) {
                if (!painter.isActive()) {
                    painter.begin(viewport());
                    painter.setClipRegion(event->region());
                    painter.setRenderHint(QPainter::Antialiasing);
                    painter.setPen(Qt::NoPen);
                    painter.setBrush(m_pSyntax->m_objTheme.m_clrShade);
                }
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
                if (block.userData()&&!m_pSyntax->m_bLiteral&&block.blockNumber()!=m_pSyntax->m_nCaret) {
                    overlays.append({block,bounds});
                }
                continue;
            }
            if (!painting) {
                const bool header=IsHeader(block);
                const bool badge=header&&foldedFence(block);
                start=header?qFloor(badge?bounds.center().y():bounds.top()):qFloor(bounds.top())-10;
                if (badge) {
                    overlays.append({block,bounds});
                }
                painting=true;
            }
            if (block.userState()<=0||!block.next().isValid()) {
                finish(qCeil(bounds.bottom()));
            }
        }
        if (painting) {
            finish(bottom+10);
        }
        return overlays;
    }

    void paintTableRow(QPainter &painter,const QRect &rect,const QString &text,
                       const Markdown::TableRow &row,bool beforeDivider) const {
        const int columns=row.m_lstAlign.size();
        if (columns<=0||rect.isEmpty()) {
            return;
        }
        const auto &theme=m_pSyntax->m_objTheme;
        const bool head=row.m_bHeader||row.m_bSeparator;
        const auto cells=text.mid(1,text.size()-2).split('|');
        auto stroke=theme.m_clrMuted;
        stroke.setAlpha(135);
        painter.save();
        painter.setRenderHint(QPainter::Antialiasing,false);
        painter.fillRect(rect,head?theme.m_clrShade:theme.m_clrPaper);
        auto cellFont=m_pSyntax->faces.font(qMax(8,m_pSyntax->sizes[7]-1));
        cellFont.setWeight(head?QFont::DemiBold:QFont::Normal);
        painter.setFont(cellFont);
        const auto metrics=painter.fontMetrics();
        for (int col=0;col<columns;++col) {
            const int left=rect.left()+rect.width()*col/columns;
            const int right=rect.left()+rect.width()*(col+1)/columns;
            painter.setPen(stroke);
            painter.drawLine(left,rect.top(),left,rect.bottom());
            const int pad=qMin(10,(right-left)/5);
            if (!row.m_bSeparator&&right>left+2*pad) {
                QRect box(left+pad,rect.top(),right-left-2*pad,rect.height());
                painter.setPen(head?theme.m_clrAccent:theme.m_clrInk);
                painter.drawText(box,Qt::AlignVCenter|row.m_lstAlign[col],
                                 metrics.elidedText(cells.value(col).trimmed(),Qt::ElideRight,box.width()));
            }
        }
        painter.setPen(stroke);
        if (row.m_bHeader) {
            painter.drawLine(rect.topLeft(),rect.topRight());
        }
        painter.drawLine(rect.topRight(),rect.bottomRight());
        if (!beforeDivider) {
            painter.drawLine(rect.bottomLeft(),rect.bottomRight());
        }
        painter.restore();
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
        const auto overlays=paintCodeBackground(_pEvent,first,c_nTop);
        QTextEdit::paintEvent(_pEvent);
        if (overlays.isEmpty()) {
            return;
        }
        // 只在原生文字层上补画已标记的元素，复用铺底时的矩形。
        QPainter painter(viewport());
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setClipRegion(_pEvent->region());
        const auto &theme=m_pSyntax->m_objTheme;
        for (const auto &item:overlays) {
            const auto &block=item.block;
            auto line=item.bounds.toAlignedRect();
            if (auto row=TableEditing::row(block)) {
                const auto next=block.next();
                const auto neighbor=TableEditing::row(next);
                bool beforeDivider=false;
                if (neighbor&&!neighbor->m_bHeader&&next.blockNumber()!=m_pSyntax->m_nCaret) {
                    const auto bounds=document()->documentLayout()->blockBoundingRect(next);
                    line.setBottom(qFloor(bounds.top())-c_nTop-1);
                    beforeDivider=neighbor->m_bSeparator;
                }
                if (line.intersects(_pEvent->rect())) {
                    paintTableRow(painter,line,block.text().trimmed(),*row,beforeDivider);
                }
                continue;
            }
            if (!line.intersects(_pEvent->rect())) {
                continue;
            }
            if (IsHeader(block)) {
                const auto name=languageName(block);
                const auto tab=badgeRect(item.bounds,name);
                painter.save();
                painter.setFont(badgeFont());
                painter.setPen(theme.m_clrMuted);
                painter.setBrush(theme.m_clrPanel);
                painter.drawRoundedRect(tab.adjusted(1,1,-1,-1),6,6);
                painter.setPen(theme.m_clrAccent);
                painter.drawText(tab,Qt::AlignCenter,painter.fontMetrics().elidedText(name,Qt::ElideRight,tab.width()-10));
                painter.restore();
                continue;
            }
            using Mark=Markdown::Decoration;
            const auto mark=dynamic_cast<const Mark*>(block.userData());
            if (!mark) {
                continue;
            }
            if (mark->kind==Mark::Quote) {
                painter.fillRect(6,line.y(),3,line.height(),theme.m_clrAccent);
            } else if (mark->kind==Mark::Picture) {
                // 缓存可能已淘汰图片，行内仅保留路径。
                if (auto image=m_pSyntax->Preview(mark->imagePath)) {
                    auto size=image->size().scaled(image->size().boundedTo(line.size()),Qt::KeepAspectRatio);
                    painter.drawImage(QRect(line.topLeft(),size),*image);
                }
            } else {
                const auto box=checkRect(block,line);
                painter.setPen(theme.m_clrAccent);
                painter.setBrush(mark->kind==Mark::Done?theme.m_clrAccent:theme.m_clrPaper);
                painter.drawRoundedRect(box,2,2);
                if (mark->kind==Mark::Done) {
                    const auto unit=box.width()/14.0;
                    painter.setPen(QPen(theme.m_clrPaper,qMax(1.7,2*unit)));
                    const QPointF origin=box.topLeft();
                    const auto middle=origin+QPointF(6,10)*unit;
                    painter.drawLine(origin+QPointF(3,7)*unit,middle);
                    painter.drawLine(middle,origin+QPointF(11,4)*unit);
                }
            }
        }
    }
}; // 结束当前作用域
#endif // _PINENOTE_PAPER_H_
