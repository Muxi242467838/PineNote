/**
 * Copyright (c) 2026 zaxen
 * @file TableEditing.h
 * @brief Markdown 表格插入、选格与按键导航
 * @author zaxen
 * @note 共享渲染使用的表格行信息，跳过对齐分隔行
 */
#pragma once
#include "Markdown.h"

namespace TableEditing {

inline QString shortcutHelp() {
    return QString("%1 换格，%2 返回，%3 在下方增行")
        .arg(QKeySequence("Tab").toString(QKeySequence::NativeText),
             QKeySequence("Shift+Tab").toString(QKeySequence::NativeText),
             QKeySequence("Ctrl+Enter").toString(QKeySequence::NativeText));
}

inline const Markdown::TableRow *row(const QTextBlock &block) {
    return block.isValid()?dynamic_cast<const Markdown::TableRow*>(block.userData()):nullptr;
}

struct Shape {
    int columns=0;
    bool header=false;
    bool divider=false;
};

inline int rawColumns(const QTextBlock &block) {
    if (!block.isValid()||block.length()>4097) {
        return 0;
    }
    const auto text=block.text().trimmed();
    return text.size()>=3&&text.startsWith('|')&&text.endsWith('|')?int(text.count('|'))-1:0;
}

inline Shape shape(const QTextBlock &block) {
    if (const auto info=row(block)) {
        return {int(info->m_lstAlign.size()),info->m_bHeader,info->m_bSeparator};
    }
    // 源码模式不创建高亮数据。只有按下表格命令时才按需判断相邻行。
    if (!block.isValid()||block.userState()!=-1) {
        return {};
    }
    const int count=rawColumns(block);
    if (count<1) {
        return {};
    }
    const auto next=block.next();
    return {count,rawColumns(next)==count&&Markdown::IsSeparator(next.text()),Markdown::IsSeparator(block.text())};
}

inline bool inTable(const QTextBlock &block,const Shape &info) {
    if (!info.columns) {
        return false;
    }
    if (block.userState()!=-1||info.header) {
        return true;
    }
    for (auto line=block;line.isValid()&&rawColumns(line)==info.columns;line=line.previous()) {
        if (Markdown::IsSeparator(line.text())) {
            return rawColumns(line.previous())==info.columns;
        }
    }
    return false;
}

inline bool selectCell(QTextEdit &edit,const QTextBlock &block,int column) {
    const auto text=block.text();
    int left=text.indexOf('|');
    for (int i=0;i<column&&left>=0;++i) {
        left=text.indexOf('|',left+1);
    }
    const int right=text.indexOf('|',left+1);
    if (left<0||right<0) {
        return false;
    }
    int begin=left+1;
    int end=right;
    while (begin<end&&text.at(begin).isSpace()) {
        ++begin;
    }
    if (begin==end) {
        begin=end=(left+1+right)/2;
    } else {
        while (end>begin&&text.at(end-1).isSpace()) {
            --end;
        }
    }
    QTextCursor cursor(block);
    cursor.setPosition(block.position()+begin);
    cursor.setPosition(block.position()+end,QTextCursor::KeepAnchor);
    edit.setTextCursor(cursor);
    edit.ensureCursorVisible();
    return true;
}

inline bool navigate(QTextEdit &edit,QKeyEvent *event) {
    const auto mods=event->modifiers();
    const auto key=event->key();
    const bool next=(key==Qt::Key_Tab||key==Qt::Key_Backtab)&&(mods==Qt::NoModifier||mods==Qt::ShiftModifier);
    const bool add=(key==Qt::Key_Return||key==Qt::Key_Enter)&&mods==Qt::ControlModifier;
    if (!next&&!add) {
        return false;
    }
    auto cursor=edit.textCursor();
    const auto block=cursor.block();
    const auto current=shape(block);
    if (!inTable(block,current)||cursor.selectionStart()<block.position()||
        cursor.selectionEnd()>=block.position()+block.length()||
        (block.userState()==-1&&CodeFence::plainRange(block).first.isValid())) {
        return false;
    }
    const int columns=current.columns;
    const int col=qBound(0,int(block.text().left(cursor.positionInBlock()).count('|'))-1,columns-1);
    const bool back=key==Qt::Key_Backtab||mods==Qt::ShiftModifier;
    if (!add&&!current.divider) {
        const int target=col+(back?-1:1);
        if (target>=0&&target<columns) {
            return selectCell(edit,block,target);
        }
    }
    // 从表头换行时先越过对齐标记。相邻独立表格之间不跨表跳转。
    auto base=block;
    if (current.header&&!back&&shape(base.next()).divider) {
        base=base.next();
    }
    auto neighbor=back?base.previous():base.next();
    if (back&&shape(neighbor).divider) {
        neighbor=neighbor.previous();
    }
    const auto adjacent=shape(neighbor);
    if (!add&&adjacent.columns==columns&&(back?!current.header:!adjacent.header)) {
        return selectCell(edit,neighbor,back?columns-1:0);
    }
    if (back) {
        return selectCell(edit,block,0);
    }
    cursor.setPosition(base.position()+base.length()-1);
    cursor.beginEditBlock();
    cursor.insertText("\n|"+QString("  |").repeated(columns));
    cursor.endEditBlock();
    return selectCell(edit,cursor.block(),add?col:0);
}

inline QString insert(QTextEdit &edit,int columns=3,int rows=3) {
    if (edit.isReadOnly()) {
        return {};
    }
    auto cursor=edit.textCursor();
    const auto start=edit.document()->findBlock(cursor.selectionStart());
    const auto end=edit.document()->findBlock(cursor.selectionEnd());
    if (start.userState()>0||start.previous().userState()>0||
        (start.userState()==-1&&CodeFence::plainRange(start).first.isValid())) {
        return "请在代码块外插入表格";
    }
    if (inTable(start,shape(start))) {
        return "已在表格中，"+shortcutHelp();
    }
    const bool selected=cursor.hasSelection();
    QList<QStringList> content;
    if (selected) {
        if (cursor.selectionEnd()-cursor.selectionStart()>256*1024) {
            return "选区过大，请分段转换表格";
        }
        const auto source=cursor.selectedText();
        if (source.contains('|')) {
            return "选区含表格分隔符 |，请选用制表符分列的纯文本";
        }
        auto lines=source.split(QChar::ParagraphSeparator);
        if (lines.size()>1&&lines.last().isEmpty()) {
            lines.removeLast();
        }
        int width=1;
        for (const auto &line:lines) {
            const auto cells=line.split('\t');
            width=qMax(width,int(cells.size()));
            content.append(cells);
        }
        if (width>16||content.size()>1000) {
            return "一次可转换最多 16 列、1,000 行";
        }
        if (width>1) {
            columns=width;
        }
        rows=qMax(2,int(content.size()));
    } else {
        cursor.movePosition(QTextCursor::EndOfBlock);
    }
    const bool prefix=cursor.selectionStart()!=start.position();
    const bool suffix=cursor.selectionEnd()!=end.position()+end.length()-1||(cursor.selectionEnd()==end.position()&&end!=start);
    QStringList lines;
    for (int r=0;r<rows;++r) {
        QStringList cells=content.value(r);
        for (int c=cells.size();c<columns;++c) {
            cells.append(r?QString():QString("标题 %1").arg(c+1));
        }
        const QString line="| "+cells.join(" | ")+" |";
        if (line.size()>4096) {
            return "单行内容太长，请缩短后再转换";
        }
        lines.append(line);
        if (!r) {
            lines.append("|"+QString(" --- |").repeated(columns));
        }
    }
    const int top=cursor.selectionStart()+int(prefix);
    cursor.beginEditBlock();
    cursor.insertText((prefix?"\n":QString())+lines.join('\n')+(suffix?"\n":QString()));
    cursor.endEditBlock();
    edit.setFocus();
    selectCell(edit,edit.document()->findBlock(top),0);
    return shortcutHelp();
}
}
