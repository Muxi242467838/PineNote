/**
 * Copyright (c) 2026 zaxen
 * @file Formatting.h
 * @brief 格式开关与大纲像素箭头
 * @author zaxen
 * @date 2026-12-26
 * @version 开发中
 * @note 格式开关与大纲像素箭头
 */
#ifndef _PINENOTE_FORMATTING_H_ // 防止重复包含
#define _PINENOTE_FORMATTING_H_ ///< 头文件保护
#include "InlineMarkup.h"
#include "CodeFence.h"

class OutlineTree : public QTreeWidget ///< 保留原生树的键盘和鼠标折叠行为
{ // 开始处理
    const Theme &m_objTheme; ///< 与编辑器共用色板
public: ///< 由主窗口创建
    /**
     * @brief 创建大纲树
     * @param [IN] _objTheme 界面主题
     * @param [IN] _pParent 父控件
     * @return 无
     * @note 创建大纲树
     */
    OutlineTree(const Theme &_objTheme,QWidget *_pParent):QTreeWidget(_pParent),m_objTheme(_objTheme) ///< 绑定色板
    { // 开始处理
        setRootIsDecorated(true); ///< 顶层允许折叠
        setIndentation(22); ///< 给像素箭头保留点击区
    } // 结束当前作用域
    /**
     * @brief 按原版四行点阵绘制层级箭头
     * @param [IN,OUT] _pPainter 当前画笔
     * @param [IN] _rcArea 分支区域
     * @param [IN] _objIndex 当前标题
     * @return 无
     * @note 按原版四行点阵绘制层级箭头
     */
    void drawBranches(QPainter *_pPainter,const QRect &_rcArea,const QModelIndex &_objIndex) const override
    { // 开始处理
        if (!_pPainter||!_objIndex.isValid()||_rcArea.isEmpty()) ///< 校验绘制区域
        { // 开始处理
            return; ///< 无有效标题
        } // 结束当前作用域
        _pPainter->fillRect(_rcArea,m_objTheme.m_clrPanel); ///< 清除系统选中底色避免黑块
        const bool c_bParent=model()->hasChildren(_objIndex); ///< 子标题存在
        const bool c_bRight=c_bParent&&!isExpanded(_objIndex); ///< 折叠时朝右
        QColor clrInk=currentIndex()==_objIndex?m_objTheme.m_clrAccent:m_objTheme.m_clrMuted; ///< 跟随选中状态
        const int c_nX=_rcArea.right()-indentation()/2;
        const int c_nY=_rcArea.center().y();
        if (!c_bParent) {
            _pPainter->fillRect(c_nX-2,c_nY-2,4,4,clrInk);
            return;
        }
        for (int n=0;n<4;++n) ///< 七五三一阶梯
        { // 开始处理
            const int c_nSpan=(7-2*n)*2; ///< 每个像素两单位
            const int c_nOffset=(n-2)*2; ///< 四行居中
            if (c_bRight) ///< 收起
            { // 开始处理
                _pPainter->fillRect(c_nX+c_nOffset,c_nY-c_nSpan/2,2,c_nSpan,clrInk); ///< 竖条
            } // 结束当前作用域
            else ///< 展开
            { // 开始处理
                _pPainter->fillRect(c_nX-c_nSpan/2,c_nY+c_nOffset,c_nSpan,2,clrInk); ///< 横条
            } // 结束当前作用域
        } // 结束当前作用域
    } // 结束当前作用域
}; // 结束当前作用域

inline void formatRows(QTextEdit &edit,const QString &mark,int headingStep=0) {
    if (edit.isReadOnly()) {
        return;
    }
    auto cursor=edit.textCursor();
    const bool reverse=cursor.position()<cursor.anchor();
    int start=cursor.selectionStart();
    int end=cursor.selectionEnd();
    const auto first=edit.document()->findBlock(start);
    const auto last=edit.document()->findBlock(qMax(start,end-1));
    const bool heading=mark.isEmpty()||mark.startsWith('#');
    const bool quote=mark=="> ";
    static const QRegularExpression titlePattern(R"(^( {0,3})(#{1,6})(?:[ \t]+|$))");
    static const QRegularExpression quotePattern(R"(^( {0,3})(>)[ \t]?)");
    static const QRegularExpression listPattern(R"(^([ \t]*)([-+*](?:[ \t]+\[[ xX]\])?|\d{1,9}[.)])(?:[ \t]+|$))");
    const auto &pattern=heading?titlePattern:(quote?quotePattern:listPattern);
    const auto matches=[&](const QString &current) {
        if (current.isEmpty()) {
            return false;
        }
        if (heading||quote) {
            return current==mark.trimmed();
        }
        if (mark=="1. ") {
            return current.front().isDigit();
        }
        return mark=="- "?current.size()==1:current.endsWith(']');
    };
    bool strip=!headingStep;
    for (auto row=first;row.isValid()&&row.position()<=last.position();row=row.next()) {
        if (row.userState()>0||row.previous().userState()>0||row.userState()<-1) {
            return;
        }
        if (strip&&!matches(pattern.match(row.text()).captured(2))) {
            strip=false;
        }
    }
    cursor.beginEditBlock();
    // 从末行往前修改，避免前面的标记改变后续位置。整组变更一次撤销。
    for (auto row=last;row.isValid()&&row.position()>=first.position();row=row.previous()) {
        const auto text=row.text();
        const auto hit=pattern.match(text);
        const auto current=hit.captured(2);
        int indent=0;
        while (indent<text.size()&&((indent<3&&text.at(indent)==' ')||(!heading&&!quote&&text.at(indent).isSpace()))) {
            ++indent;
        }
        const int oldLength=hit.hasMatch()?hit.capturedLength()-indent:0;
        QString replacement=strip?QString():mark;
        if (headingStep) {
            const int level=qBound(0,int(current.size())+headingStep,6);
            if (level==current.size()) {
                continue;
            }
            replacement=level?QString(level,'#')+" ":QString();
        } else if (!strip&&mark=="1. ") {
            replacement=QString::number(row.blockNumber()-first.blockNumber()+1)+". ";
        } else if (!strip&&matches(current)) {
            continue;
        }
        if (text.mid(indent,oldLength)==replacement) {
            continue;
        }
        const int pos=row.position()+indent;
        cursor.setPosition(pos);
        cursor.setPosition(pos+oldLength,QTextCursor::KeepAnchor);
        cursor.insertText(replacement);
        const auto shift=[&](int p) {
            return p<pos?p:pos+int(replacement.size())+qMax(0,p-pos-oldLength);
        };
        start=shift(start);
        end=shift(end);
    }
    cursor.endEditBlock();
    cursor.setPosition(reverse?end:start);
    cursor.setPosition(reverse?start:end,QTextCursor::KeepAnchor);
    edit.setTextCursor(cursor);
    edit.setFocus();
}

inline void toggleCodeFence(QTextEdit &edit,QChar symbol) {
    if (edit.isReadOnly()) {
        return;
    }
    auto cursor=edit.textCursor();
    int start=cursor.selectionStart();
    int end=cursor.selectionEnd();
    const bool reverse=cursor.position()<cursor.anchor();
    auto first=edit.document()->findBlock(start);
    auto last=edit.document()->findBlock(qMax(start,end-1));
    QTextBlock open,close;
    if (first.userState()>0||first.previous().userState()>0) {
        open=first.userState()>0?first:first.previous();
        while (open.previous().userState()>0) {
            open=open.previous();
        }
        close=open.next();
        while (close.isValid()&&close.userState()>0) {
            close=close.next();
        }
    } else if (first.userState()==-1) {
        const auto range=CodeFence::plainRange(first);
        open=range.first;
        close=range.second;
    }
    if (open.isValid()&&(!close.isValid()||last.position()>close.position())) {
        return;
    }
    if (open.isValid()) {
        const int base=open.position();
        const int body=open.next().position();
        const int limit=qMax(body,close.position()-1);
        start=base+qBound(body,start,limit)-body;
        end=base+qBound(body,end,limit)-body;
        cursor.beginEditBlock();
        cursor.setPosition(close.position()+close.length()-1);
        cursor.setPosition(limit,QTextCursor::KeepAnchor);
        cursor.removeSelectedText();
        cursor.setPosition(base);
        cursor.setPosition(body,QTextCursor::KeepAnchor);
        cursor.removeSelectedText();
        cursor.endEditBlock();
    } else {
        int width=3;
        for (auto row=first;row.isValid()&&row.position()<=last.position();row=row.next()) {
            const auto text=row.text().trimmed();
            if (text.size()>=width&&CodeFence::closing(text,2*width+int(symbol=='~'))) {
                width=text.size()+1;
            }
        }
        // 总是包住整行，不在段首、段尾额外插入空行。
        const auto fence=QString(width,symbol);
        const int bottom=last.position()+last.length()-1;
        end=qMin(end,bottom);
        cursor.beginEditBlock();
        cursor.setPosition(bottom);
        cursor.insertText("\n"+fence);
        cursor.setPosition(first.position());
        cursor.insertText(fence+"\n");
        cursor.endEditBlock();
        start+=width+1;
        end+=width+1;
    }
    cursor.setPosition(reverse?end:start);
    cursor.setPosition(reverse?start:end,QTextCursor::KeepAnchor);
    edit.setTextCursor(cursor);
    edit.setFocus();
}

inline void insertMarkdownLink(QTextEdit &edit) {
    auto cursor=edit.textCursor();
    if (edit.isReadOnly()||cursor.selectedText().contains(QChar::ParagraphSeparator)) {
        return;
    }
    const int start=cursor.selectionStart();
    const bool hasText=cursor.hasSelection();
    const auto label=hasText?cursor.selectedText():QString("链接文字");
    const QString url="https://";
    cursor.insertText("["+label+"]("+url+")");
    cursor.setPosition(start+(hasText?label.size()+3:1));
    cursor.setPosition(cursor.position()+(hasText?url.size():label.size()),QTextCursor::KeepAnchor);
    edit.setTextCursor(cursor);
    edit.setFocus();
}

/**
 * @brief 切换行前缀或成对标记并保留内容选区
 * @param [IN,OUT] _objEdit 编辑器
 * @param [IN] _strLeft 起始标记
 * @param [IN] _strRight 结束标记
 * @return 无
 * @note 切换行前缀或成对标记并保留内容选区
 */
inline void ToggleFormat(QTextEdit &_objEdit,const QString &_strLeft,const QString &_strRight)
{ // 开始处理
    if (_objEdit.isReadOnly()||_strLeft.isEmpty()) ///< 防止误写
    { // 开始处理
        return; ///< 不修改
    } // 结束当前作用域
    auto objCursor=_objEdit.textCursor(); ///< 原选区
    const bool reversed=objCursor.position()<objCursor.anchor();
    int nStart=objCursor.selectionStart(); ///< 文档起点
    int nEnd=objCursor.selectionEnd(); ///< 文档终点

    if (_strRight.isEmpty()) {
        formatRows(_objEdit,_strLeft);
        return;
    }
    if (_strLeft.contains('\n')) {
        toggleCodeFence(_objEdit,_strLeft.contains('~')?QChar('~'):QChar(96));
        return;
    }
    {
        const auto c_objBlock=_objEdit.document()->findBlock(nStart); ///< 仅检查附近标记
        const int c_nSize=_strLeft.size(); ///< 标记长度
        auto objRange=objCursor; ///< 安全截取上下文
        objRange.setPosition(qMax(0,nStart-c_nSize-2)); ///< 左侧多看两个星号
        objRange.setPosition(nStart,QTextCursor::KeepAnchor); ///< 限制范围
        const QString c_strBefore=objRange.selectedText().replace(QChar::ParagraphSeparator,'\n'); ///< 左邻
        objRange.setPosition(nEnd); ///< 右邻起点
        objRange.setPosition(qMin(int(nEnd+_strRight.size()+2),_objEdit.document()->characterCount()-1),QTextCursor::KeepAnchor); ///< 防止越界
        const QString c_strAfter=objRange.selectedText().replace(QChar::ParagraphSeparator,'\n'); ///< 右邻
        bool bOutside=c_strBefore.endsWith(_strLeft)&&c_strAfter.startsWith(_strRight); ///< 已包裹选区
        QString strText=objCursor.selectedText().replace(QChar::ParagraphSeparator,'\n'); ///< 正文
        bool bInside=strText.size()>=c_nSize+_strRight.size()&&strText.startsWith(_strLeft)&&strText.endsWith(_strRight); ///< 选中含标记内容
        if (_strLeft=="*") ///< 粗体的两个星号不等于斜体
        { // 开始处理
            bOutside=bOutside&&(!c_strBefore.endsWith("**")||c_strBefore.endsWith("***")); ///< 区分粗斜组合
            bInside=bInside&&(!strText.startsWith("**")||strText.startsWith("***")); ///< 保留粗体
        } // 结束当前作用域

        if (!bOutside&&c_objBlock.isValid()&&c_objBlock.length()<=4097) {
            const int base=c_objBlock.position();
            const auto hit=inlineAt(c_objBlock.text(),nStart-base,nEnd-base);
            const auto marker=hit.captured(1);
            const bool removeCode=marker.startsWith(QChar(96))&&_strLeft==QString(QChar(96));
            if (removeCode||(_strLeft=="~~"&&marker=="~~")||(_strLeft=="**"&&isStrong(marker))||(_strLeft=="*"&&isEmphasis(marker))) {
                // 只去掉切换的那层标记，保留另一种强调和选区方向。
                const int count=removeCode?marker.size():c_nSize;
                const int left=base+hit.capturedStart();
                const int right=base+hit.capturedEnd()-count;
                const auto adjust=[&](int pos) {
                    return qBound(left,pos-count,right-count);
                };
                const int anchor=adjust(objCursor.anchor());
                const int position=adjust(objCursor.position());
                objCursor.beginEditBlock();
                for (int at:{right,left}) {
                    objCursor.setPosition(at);
                    objCursor.setPosition(at+count,QTextCursor::KeepAnchor);
                    objCursor.removeSelectedText();
                }
                objCursor.endEditBlock();
                objCursor.setPosition(anchor);
                objCursor.setPosition(position,QTextCursor::KeepAnchor);
                _objEdit.setTextCursor(objCursor);
                _objEdit.setFocus();
                return;
            }
        }
        if (bOutside) ///< 删除相邻标记
        { // 开始处理
            nStart-=c_nSize; ///< 包括前缀
            objCursor.setPosition(nStart); ///< 定位选区
            objCursor.setPosition(nEnd+_strRight.size(),QTextCursor::KeepAnchor); ///< 包括后缀
            objCursor.insertText(strText); ///< 一次替换
        } // 结束当前作用域
        else if (bInside) ///< 包含标记的选区
        { // 开始处理
            strText=strText.sliced(c_nSize,strText.size()-c_nSize-_strRight.size()); ///< 去掉一层
            objCursor.insertText(strText); ///< 保留内部文字
        } // 结束当前作用域
        else ///< 首次应用
        { // 开始处理
            objCursor.insertText(_strLeft+strText+_strRight); ///< 添加一层
            nStart+=c_nSize; ///< 光标进入标记
        } // 结束当前作用域
        nEnd=nStart+strText.size(); ///< 恢复原选区

    } // 结束当前作用域
    objCursor.setPosition(reversed?nEnd:nStart); ///< 选区开始
    objCursor.setPosition(reversed?nStart:nEnd,QTextCursor::KeepAnchor); ///< 保留原内容
    _objEdit.setTextCursor(objCursor); ///< 同步编辑器
    _objEdit.setFocus(); ///< 回到正文
} // 结束当前作用域
#endif // _PINENOTE_FORMATTING_H_
