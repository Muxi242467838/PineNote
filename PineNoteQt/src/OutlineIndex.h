#pragma once
#include "Base.h"

class OutlineIndex {
    QList<int> markers;
    QList<int> headings;
    QList<QTreeWidgetItem*> items;
    int blockCount=0;

    static void shiftAfter(QList<int> &rows,int end,int delta) {
        auto it=std::upper_bound(rows.begin(),rows.end(),end);
        while (it!=rows.end()) {
            *it+=delta;
            ++it;
        }
    }

public:
    static const QRegularExpression &titlePattern() {
        static const QRegularExpression heading(R"(^ {0,3}(#{1,6})\s+(.+))");
        return heading;
    }
    static bool possibleMarker(const QTextBlock &block) {
        if (block.length()<2) {
            return false;
        }
        // 标题和围栏只可能以空白或这三个符号开始，普通长行不需要复制和正则匹配。
        const auto first=block.document()->characterAt(block.position());
        return first=='#'||first=='~'||first==QChar(96)||first.isSpace();
    }
    static bool isMarker(const QString &text) {
        static const QRegularExpression marker(R"(^\s*(?:#{1,6}(?:\s|$)|~{3,}|\x60{3,}))");
        return marker.match(text).hasMatch();
    }
    void reset(int count) {
        markers.clear();
        headings.clear();
        items.clear();
        blockCount=count;
    }
    void addMarker(int line) {
        markers.append(line);
    }
    void addHeading(int line,QTreeWidgetItem *item) {
        item->setData(0,Qt::UserRole,items.size());
        items.append(item);
        headings.append(line);
    }
    QTreeWidgetItem *nearest(int line) const {
        const auto it=std::upper_bound(headings.cbegin(),headings.cend(),line);
        return it==headings.cbegin()?nullptr:items.at(it-headings.cbegin()-1);
    }
    int lineFor(QTreeWidgetItem *item) const {
        const int index=item->data(0,Qt::UserRole).toInt();
        return headings.value(index,-1);
    }

    // 只有结构变化才重建标题树。正文换行只移动后续索引，不触碰树控件。
    bool update(QTextDocument *doc,int position,int added,bool composing) {
        const auto first=doc->findBlock(position);
        // 输入法会将当前行连同段落终止符一并通知，右端是开区间。
        const int delta=doc->blockCount()-blockCount;
        const int limit=position+qMax(0,added-(composing&&delta==0?1:0));
        const auto last=doc->findBlock(qMin(limit,doc->characterCount()-1));
        if (!first.isValid()||!last.isValid()) {
            return false;
        }
        const int begin=first.blockNumber();
        const int oldEnd=last.blockNumber()-delta;
        if (oldEnd<begin) {
            return false;
        }
        auto marker=std::lower_bound(markers.cbegin(),markers.cend(),begin);
        if (marker!=markers.cend()&&*marker<=oldEnd) {
            if (delta||begin!=oldEnd) {
                return false;
            }
            auto item=nearest(begin);
            const auto title=titlePattern().match(first.text());
            if (!item||lineFor(item)!=begin||!title.hasMatch()||
                item->data(0,Qt::UserRole+1).toInt()!=title.capturedLength(1)) {
                return false;
            }
            item->setText(0,title.captured(2).trimmed());
            item->setData(0,Qt::UserRole+2,title.capturedStart(2));
            return true;
        }
        for (auto block=first;block.isValid();block=block.next()) {
            if (possibleMarker(block)&&isMarker(block.text())) {
                return false;
            }
            if (block==last) {
                break;
            }
        }
        if (delta) {
            shiftAfter(markers,oldEnd,delta);
            shiftAfter(headings,oldEnd,delta);
            blockCount=doc->blockCount();
        }
        return true;
    }
};
