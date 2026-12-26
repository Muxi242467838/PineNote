#pragma once
#include <QtGui/private/qtextdocument_p.h>

// PineNote 只有纯文本。行距是视图属性，不能用 mergeBlockFormat 写入撤销栈。
// 将依赖 Qt 私有块格式表的代码限定在这里，只替换行高，保留原段落的其余属性。
inline void setDisplaySpacing(QTextDocument *document,int percent,int start,int length) {
    if (start<0||start>=document->characterCount()||length<0) {
        return;
    }
    auto formats=QTextDocumentPrivate::get(document)->formatCollection();
    const int end=start+qMin(length,document->characterCount()-start);
    int oldIndex=-1;
    int replacement=-1;
    int first=-1;
    int last=0;
    for (auto block=document->findBlock(start);block.isValid()&&block.position()<=end;block=block.next()) {
        const auto data=QTextDocumentPrivate::block(block);
        if (data->format!=oldIndex) {
            oldIndex=data->format;
            auto format=formats->blockFormat(oldIndex);
            replacement=oldIndex;
            if (format.lineHeightType()!=QTextBlockFormat::ProportionalHeight||format.lineHeight()!=percent) {
                format.setLineHeight(percent,QTextBlockFormat::ProportionalHeight);
                replacement=formats->indexForFormat(format);
            }
        }
        if (replacement==oldIndex) {
            continue;
        }
        data->format=replacement;
        data->invalidate();
        if (first<0) {
            first=block.position();
        }
        last=block.position()+block.length();
    }
    if (first>=0) {
        document->markContentsDirty(first,last-first);
    }
}
