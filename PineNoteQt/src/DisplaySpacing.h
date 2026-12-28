#pragma once
#include <QtGui/private/qtextdocument_p.h>
#include <QTextEdit>

// 行距、围栏留白和清单缩进只影响排版，不能用 mergeBlockFormat 写入撤销栈。
// Qt 私有块格式表的访问都放在这里。高亮器已负责通知布局更新。
inline void setBlockSpacing(QTextDocument *doc,const QTextBlock &block,bool opening=false,qreal hanging=0,int leading=100,int picture=0) {
    auto format=block.blockFormat();
    const int gap=opening?8:0;
    // 图片按实际显示高度占位，切回源码或继承到下一段时恢复正文行距。
    const bool reset=!picture&&format.lineHeightType()==QTextBlockFormat::FixedHeight;
    if (!reset&&(!picture||(format.lineHeightType()==QTextBlockFormat::FixedHeight&&format.lineHeight()==picture))&&
        format.bottomMargin()==gap&&format.leftMargin()==hanging&&format.textIndent()==-hanging) {
        return;
    }
    if (picture||reset) {
        format.setLineHeight(picture?picture:leading,picture?QTextBlockFormat::FixedHeight:QTextBlockFormat::ProportionalHeight);
    }
    format.setBottomMargin(gap);
    format.setLeftMargin(hanging);
    format.setTextIndent(-hanging);
    auto data=QTextDocumentPrivate::block(block);
    data->format=QTextDocumentPrivate::get(doc)->formatCollection()->indexForFormat(format);
    data->invalidate();
}

// Qt 从段落前的换行符取空行和光标的字体。高亮器的零长度区间不会生效。
// 只改显示所用的格式索引，保留换行、正文和撤销栈，首字继承的临时格式要立即还原。
class EmptyCodeLines {
    static constexpr int originalFormat=QTextFormat::UserProperty+0x504e;
    QSet<int> temporary;
    static int baseIndex(QTextFormatCollection *formats,int index) {
        bool ok=false;
        const int saved=formats->charFormat(index).property(originalFormat).toInt(&ok);
        if (ok&&saved>=0&&saved<formats->numFormats()&&formats->format(saved).isCharFormat()) {
            return saved;
        }
        return index;
    }
public:
    void clear() { temporary.clear(); }

    void prepareTyping(QTextEdit &editor) const {
        if (temporary.isEmpty()) {
            return;
        }
        const auto cursor=editor.textCursor();
        const auto block=cursor.block();
        if (cursor.hasSelection()||block.length()!=1||!temporary.contains(block.charFormatIndex())) {
            return;
        }
        // 让首字与后续按键使用同一个原始格式，以便一次撤销连续输入。
        auto formats=QTextDocumentPrivate::get(editor.document())->formatCollection();
        editor.setCurrentCharFormat(formats->charFormat(baseIndex(formats,block.charFormatIndex())));
    }

    void update(QTextDocument *document,const QTextBlock &block,const QTextCharFormat *code=nullptr) {
        if (!code&&temporary.isEmpty()) {
            return;
        }
        auto doc=QTextDocumentPrivate::get(document);
        auto &fragments=doc->fragmentMap();
        auto formats=doc->formatCollection();
        const int start=block.position();
        const int end=start+block.length()-1;
        auto node=fragments.findNode(qMax(0,start-1));
        bool changed=false;
        while (node&&int(fragments.position(node))<end) {
            auto &index=fragments.fragment(node)->format;
            const int base=temporary.contains(index)?baseIndex(formats,index):index;
            int next=base;
            if (code&&start==end&&int(fragments.position(node))==start-1&&fragments.size(node)==1) {
                auto display=formats->charFormat(base);
                display.setProperty(originalFormat,base);
                display.setProperty(QTextFormat::FontFamilies,code->property(QTextFormat::FontFamilies));
                display.setFontPointSize(code->fontPointSize());
                next=formats->indexForFormat(display);
                temporary.insert(next);
            }
            if (next!=index) {
                index=next;
                changed=true;
            }
            node=fragments.next(node);
        }
        if (changed) {
            QTextDocumentPrivate::block(block)->invalidate();
        }
    }
};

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
            if (format.lineHeightType()!=QTextBlockFormat::FixedHeight&&format.lineHeight()!=percent) {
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
