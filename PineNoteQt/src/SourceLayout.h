/**
 * Copyright (c) 2026 zaxen
 * @file SourceLayout.h
 * @brief 大文件源码模式的增量段落排版
 * @author zaxen
 * @note 沿用 Qt 原生字形、换行、选区、光标及预编辑，按修改范围更新纵坐标
 */
#pragma once
#include <QAbstractTextDocumentLayout>
#include <QPainter>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextFrame>
#include <QtMath>
#include <QElapsedTimer>
#include <QTimer>
#include <algorithm>

class SourceLayout final : public QAbstractTextDocumentLayout {
    // 末项是最后一段的底部。段落高度不变时无需访问后续文本。
    QList<qreal> tops;
    QSizeF extent;
    QTimer more;
    int blocks=0;
    qreal lineEstimate=0;
    int ready() const { return int(tops.size())-1; }
    int indexAt(qreal y) const {
        const int index=int(std::upper_bound(tops.cbegin(),tops.cend(),y)-tops.cbegin())-1;
        return qBound(0,index,int(tops.size())-2);
    }

    qreal arrange(QTextBlock block,qreal width) {
        block.clearLayout();
        auto layout=block.layout();
        auto option=document()->defaultTextOption();
        option.setTextDirection(block.textDirection());
        layout->setTextOption(option);
        layout->setPosition({});
        const auto format=block.blockFormat();
        qreal height=0;
        layout->beginLayout();
        for (;;) {
            auto line=layout->createLine();
            if (!line.isValid()) {
                break;
            }
            line.setLeadingIncluded(true);
            line.setLineWidth(width);
            line.setPosition({0,height});
            const auto raw=qCeil(line.ascent()+line.descent()+line.leading());
            // 与 Qt 的 26.6 定点坐标一致，避免小数像素四舍五入后在长文中累积偏差。
            height+=qFloor(format.lineHeight(raw)*64)/64.0;
        }
        layout->endLayout();
        block.setLineCount(layout->lineCount());
        return qMax(1.0,height);
    }

    // 首屏立即排版，剩余段落分帧完成。跳转到尚未排版的位置时同步补齐所需范围。
    void append(int until,bool limited=false) {
        auto doc=document();
        if (until<=ready()||!doc->isLayoutEnabled()||blocks!=doc->blockCount()) {
            return;
        }
        QElapsedTimer budget;
        budget.start();
        const auto width=extent.width()-2*doc->documentMargin();
        auto block=doc->findBlockByNumber(ready());
        while (block.isValid()&&ready()<until) {
            tops.append(tops.last()+arrange(block,width));
            block=block.next();
            if (limited&&ready()%16==0&&budget.elapsed()>=4) {
                break;
            }
        }
    }

    void publishSize() {
        auto height=tops.last()+document()->documentMargin();
        if (ready()<blocks) {
            height+=(blocks-ready())*lineEstimate;
            more.start();
        } else {
            more.stop();
        }
        if (extent.height()!=height) {
            extent.setHeight(height);
            emit documentSizeChanged(extent);
        }
    }

    void ensureY(qreal y) const {
        auto self=const_cast<SourceLayout*>(this);
        while (ready()<blocks&&tops.size()>=2&&y>=tops.last()) {
            const auto before=ready();
            self->append(qMin(blocks,before+128));
            if (ready()==before) {
                break;
            }
        }
    }

    void documentChanged(int from,int removed,int added) override {
        auto doc=document();
        if (!doc->isLayoutEnabled()) {
            return;
        }
        const auto old=extent;
        const int count=doc->blockCount();
        const auto margin=doc->documentMargin();
        const qreal width=doc->textWidth()>0?qMax(1.0,doc->textWidth()-2*margin):1000000.0;
        const int delta=count-blocks;
        const int limit=doc->characterCount()-1;
        auto first=doc->findBlock(qBound(0,from,limit)).blockNumber();
        auto last=doc->findBlock(qBound(0,from+added,limit)).blockNumber();
        const bool rebuild=tops.size()<2||from<0||first<0||last<first||last-delta<first||
            last-delta+1>=tops.size()||width+2*margin!=extent.width()||
            (from==0&&added>=limit&&removed==0);
        blocks=count;
        if (rebuild) {
            more.stop();
            tops.clear();
            tops.reserve(count+1);
            tops.append(margin);
            extent.setWidth(width+2*margin);
            append(qMin(count,160));
            lineEstimate=(tops.last()-margin)/qMax(1,ready());
            if (old.width()!=extent.width()) {
                extent.setHeight(-1);
            }
            publishSize();
            emit update();
            return;
        }
        const qreal oldEnd=tops[last-delta+1];
        if (delta>0) {
            tops.insert(first+1,delta,0.0);
        } else if (delta<0) {
            tops.remove(first+1,-delta);
        }
        const qreal top=tops[first];
        auto block=doc->findBlockByNumber(first);
        for (int i=first;i<=last;++i) {
            tops[i+1]=tops[i]+arrange(block,width);
            block=block.next();
        }
        const qreal shift=tops[last+1]-oldEnd;
        if (shift!=0) {
            for (qsizetype i=last+2;i<tops.size();++i) {
                tops[i]+=shift;
            }
        }
        const qreal bottom=shift==0?tops[last+1]:qMax(old.height(),tops.last()+margin);
        if (shift||delta) {
            publishSize();
        }
        emit update(QRectF(0,top-2,extent.width(),bottom-top+4));
    }

public:
    explicit SourceLayout(QTextDocument *doc):QAbstractTextDocumentLayout(doc) {
        more.setSingleShot(true);
        more.setInterval(5);
        connect(&more,&QTimer::timeout,this,[this] {
            if (!document()->isLayoutEnabled()) {
                return;
            }
            append(blocks,true);
            if (ready()<blocks) {
                more.start();
            } else {
                publishSize();
            }
        });
    }

    int pageCount() const override { return 1; }
    QSizeF documentSize() const override { return extent; }
    QRectF frameBoundingRect(QTextFrame *) const override { return {{0,0},extent}; }
    QRectF blockBoundingRect(const QTextBlock &block) const override {
        const int i=block.blockNumber();
        if (i>=ready()&&i<blocks&&!tops.isEmpty()) {
            auto self=const_cast<SourceLayout*>(this);
            self->append(i+1);
            if (ready()==blocks||tops.last()>extent.height()) {
                self->publishSize();
            }
        }
        if (i<0||i+1>=tops.size()) {
            return {};
        }
        const auto margin=document()->documentMargin();
        return {margin,tops[i],extent.width()-2*margin,tops[i+1]-tops[i]};
    }

    int hitTest(const QPointF &point,Qt::HitTestAccuracy accuracy) const override {
        if (tops.size()<2) {
            return accuracy==Qt::ExactHit?-1:0;
        }
        ensureY(point.y());
        if (point.y()<tops.first()||point.y()>=tops.last()) {
            if (accuracy==Qt::ExactHit) {
                return -1;
            }
            return point.y()<tops.first()?0:document()->characterCount()-1;
        }
        const auto block=document()->findBlockByNumber(indexAt(point.y()));
        if (!block.isValid()) {
            return -1;
        }
        const auto local=point-blockBoundingRect(block).topLeft();
        auto layout=block.layout();
        int n=layout->lineCount()-1;
        if (n<0) {
            return block.position();
        }
        while (n&&layout->lineAt(n).y()>local.y()) {
            --n;
        }
        const auto line=layout->lineAt(n);
        if (accuracy==Qt::ExactHit) {
            if (!line.naturalTextRect().contains(local)) {
                return -1;
            }
            return block.position()+line.xToCursor(local.x(),QTextLine::CursorOnCharacter);
        }
        return block.position()+line.xToCursor(local.x());
    }

    void draw(QPainter *painter,const PaintContext &context) override {
        if (tops.size()<2) {
            return;
        }
        const auto clip=context.clip.isValid()?context.clip:QRectF(QPointF(),extent);
        ensureY(clip.bottom());
        const int first=indexAt(clip.top());
        const int last=indexAt(clip.bottom());
        auto block=document()->findBlockByNumber(first);
        painter->save();
        painter->setPen(context.palette.color(QPalette::Text));
        const auto margin=document()->documentMargin();
        for (int i=first;i<=last&&block.isValid();++i,block=block.next()) {
            const QPointF pos(margin,tops[i]);
            auto layout=block.layout();
            QList<QTextLayout::FormatRange> selected;
            const int begin=block.position();
            for (const auto &item:context.selections) {
                const int start=item.cursor.selectionStart()-begin;
                const int length=item.cursor.selectionEnd()-begin-start;
                if (length>0&&start<block.length()&&start+length>0) {
                    selected.append({start,length,item.format});
                } else if (!length&&start>=0&&start<block.length()&&item.format.boolProperty(QTextFormat::FullWidthSelection)) {
                    auto line=layout->lineForTextPosition(start);
                    if (line.isValid()) {
                        selected.append({line.textStart(),line.textLength()+int(line.lineNumber()==layout->lineCount()-1),item.format});
                    }
                }
            }
            layout->draw(painter,pos,selected,clip);
            int caret=context.cursorPosition-begin;
            if (context.cursorPosition < -1&&!layout->preeditAreaText().isEmpty()) {
                caret=layout->preeditAreaPosition()-context.cursorPosition-2;
            }
            if (caret>=0&&caret<block.length()+layout->preeditAreaText().size()) {
                auto width=property("cursorWidth");
                layout->drawCursor(painter,pos,caret,width.isValid()?width.toInt():1);
            }
        }
        painter->restore();
    }
};
