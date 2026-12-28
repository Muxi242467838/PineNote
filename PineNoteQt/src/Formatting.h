// Copyright (c) 2026 zaxen
// 格式开关与大纲像素箭头。
#ifndef _PINENOTE_FORMATTING_H_
#define _PINENOTE_FORMATTING_H_
#include "InlineMarkup.h"
#include "CodeFence.h"

class OutlineTree : public QTreeWidget
{
    const Theme &m_objTheme;
public:
    OutlineTree(const Theme &_objTheme,QWidget *_pParent):QTreeWidget(_pParent),m_objTheme(_objTheme)
    {
        setRootIsDecorated(true);
        setIndentation(22);
    }

    // 保留树控件的折叠操作，只替换分支箭头的绘制。
    void drawBranches(QPainter *_pPainter,const QRect &_rcArea,const QModelIndex &_objIndex) const override
    {
        if (!_pPainter||!_objIndex.isValid()||_rcArea.isEmpty())
        {
            return;
        }
        _pPainter->fillRect(_rcArea,m_objTheme.m_clrPanel);
        const bool c_bParent=model()->hasChildren(_objIndex);
        const bool c_bRight=c_bParent&&!isExpanded(_objIndex);
        QColor clrInk=currentIndex()==_objIndex?m_objTheme.m_clrAccent:m_objTheme.m_clrMuted;
        const int c_nX=_rcArea.right()-indentation()/2;
        const int c_nY=_rcArea.center().y();
        if (!c_bParent) {
            _pPainter->fillRect(c_nX-2,c_nY-2,4,4,clrInk);
            return;
        }
        for (int n=0;n<4;++n)
        {
            const int c_nSpan=(7-2*n)*2;
            const int c_nOffset=(n-2)*2;
            if (c_bRight)
            {
                _pPainter->fillRect(c_nX+c_nOffset,c_nY-c_nSpan/2,2,c_nSpan,clrInk);
            }
            else
            {
                _pPainter->fillRect(c_nX-c_nSpan/2,c_nY+c_nOffset,c_nSpan,2,clrInk);
            }
        }
    }
};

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

// 选区已在代码块内时先定位两端围栏，再去掉整对标记。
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

// 选区可能包含标记，也可能只包含正文。切换后仍选中原来的内容。
inline void ToggleFormat(QTextEdit &_objEdit,const QString &_strLeft,const QString &_strRight)
{
    if (_objEdit.isReadOnly()||_strLeft.isEmpty())
    {
        return;
    }
    auto objCursor=_objEdit.textCursor();
    const bool reversed=objCursor.position()<objCursor.anchor();
    int nStart=objCursor.selectionStart();
    int nEnd=objCursor.selectionEnd();

    if (_strRight.isEmpty()) {
        formatRows(_objEdit,_strLeft);
        return;
    }
    if (_strLeft.contains('\n')) {
        toggleCodeFence(_objEdit,_strLeft.contains('~')?QChar('~'):QChar(96));
        return;
    }
    {
        const auto c_objBlock=_objEdit.document()->findBlock(nStart);
        const int c_nSize=_strLeft.size();
        auto objRange=objCursor;
        objRange.setPosition(qMax(0,nStart-c_nSize-2));
        objRange.setPosition(nStart,QTextCursor::KeepAnchor);
        const QString c_strBefore=objRange.selectedText().replace(QChar::ParagraphSeparator,'\n');
        objRange.setPosition(nEnd);
        objRange.setPosition(qMin(int(nEnd+_strRight.size()+2),_objEdit.document()->characterCount()-1),QTextCursor::KeepAnchor);
        const QString c_strAfter=objRange.selectedText().replace(QChar::ParagraphSeparator,'\n');
        bool bOutside=c_strBefore.endsWith(_strLeft)&&c_strAfter.startsWith(_strRight);
        QString strText=objCursor.selectedText().replace(QChar::ParagraphSeparator,'\n');
        bool bInside=strText.size()>=c_nSize+_strRight.size()&&strText.startsWith(_strLeft)&&strText.endsWith(_strRight);
        // 两个星号只表示粗体，三个星号同时包含斜体。
        if (_strLeft=="*")
        {
            bOutside=bOutside&&(!c_strBefore.endsWith("**")||c_strBefore.endsWith("***"));
            bInside=bInside&&(!strText.startsWith("**")||strText.startsWith("***"));
        }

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
        if (bOutside)
        {
            nStart-=c_nSize;
            objCursor.setPosition(nStart);
            objCursor.setPosition(nEnd+_strRight.size(),QTextCursor::KeepAnchor);
            objCursor.insertText(strText);
        }
        else if (bInside)
        {
            strText=strText.sliced(c_nSize,strText.size()-c_nSize-_strRight.size());
            objCursor.insertText(strText);
        }
        else
        {
            objCursor.insertText(_strLeft+strText+_strRight);
            nStart+=c_nSize;
        }
        nEnd=nStart+strText.size();

    }
    objCursor.setPosition(reversed?nEnd:nStart);
    objCursor.setPosition(reversed?nStart:nEnd,QTextCursor::KeepAnchor);
    _objEdit.setTextCursor(objCursor);
    _objEdit.setFocus();
}
#endif // _PINENOTE_FORMATTING_H_
