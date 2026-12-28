#pragma once
#include "Base.h"
#include <cmath>

namespace Writing {
inline constexpr int step=1000, cap=9999;
inline constexpr int goals[]={1,100,1000,5000,10000,50000,100000,500000,1000000,3000000,6000000,(cap-1)*step};
inline const QStringList names={"落笔","百字成篇","千字初成","渐入佳境","万字长卷","笔耕不辍",
    "十万字书","洋洋洒洒","百万雄文","著作等身","笔下山河","到达顶峰","首位好友","首次聊天"};

inline int level(qint64 xp) {
    return int(qBound<qint64>(qint64(1),1+xp/step,qint64(cap)));
}
inline int progress(qint64 xp) {
    return level(xp)==cap?step:int(xp%step);
}
// 写作成就按累计经验解锁，最后两项分别读取好友和聊天标记。
inline bool earned(int index,qint64 xp,int flags) {
    if (index<0||index>=names.size()) {
        return false;
    }
    return index<12?xp>=goals[index]:(flags&(1<<(index-12)))!=0;
}
inline QString detail(int index,qint64 xp) {
    if (index==11) {
        return level(xp)==cap?"已解锁 · Lv.9999":"未知";
    }
    if (index>=12) {
        return index==12?"成功添加一位好友":"发出第一条消息";
    }
    return "累计输入 "+(goals[index]>=10000?QString::number(goals[index]/10000)+" 万":QLocale(QLocale::English).toString(goals[index]))+" 字";
}

inline const QStringList &badges() {
    static const auto rows=ReadText(":/medals.txt").trimmed().split('\n',Qt::SkipEmptyParts);
    return rows;
}

inline QString glyph(QChar c) {
    static const QString alphabet="0123456789LVv./!MAX";
    static const QStringList shapes={
        "###/#.#/#.#/#.#/###",".#./##./.#./.#./###","###/..#/###/#../###","###/..#/.##/..#/###",
        "#.#/#.#/###/..#/..#","###/#../###/..#/###","###/#../###/#.#/###","###/..#/.#./.#./.#.",
        "###/#.#/###/#.#/###","###/#.#/###/..#/###","#../#../#../#../###","#.#/#.#/#.#/#.#/.#.",
        ".../#.#/#.#/#.#/.#.","././././#","..#/..#/.#./#../#..","#/#/#/./#",
        "#...#/##.##/#.#.#/#...#/#...#",".#./#.#/###/#.#/#.#","#.#/#.#/.#./#.#/#.#"};
    return shapes.value(alphabet.indexOf(c));
}

inline int textWidth(const QString &text,int unit) {
    int w=0;
    for (QChar ch:text) {
        w+=(glyph(ch).indexOf('/')+1)*unit;
    }
    return qMax(0,w-unit);
}
inline void pixels(QPainter &pen,const QString &text,int x,int y,int unit,QColor color) {
    for (QChar ch:text) {
        const auto shape=glyph(ch);
        const int stride=shape.indexOf('/')+1;
        if (!stride) {
            continue;
        }
        for (int i=0;i<shape.size();++i) {
            if (shape[i]=='#') {
                pen.fillRect(x+(i%stride)*unit,y+(i/stride)*unit,unit,unit,color);
            }
        }
        x+=stride*unit;
    }
}
inline int barCells(const QRect &rect) {
    return qBound(10,rect.width()/6,50);
}

inline void drawBar(QPainter &p,QRect rect,qint64 xp,const Theme &theme) {
    const int cells=barCells(rect);
    const int value=progress(xp);
    for (int i=0;i<cells;++i) {
        int x=rect.x()+i*rect.width()/cells;
        int w=rect.x()+(i+1)*rect.width()/cells-x-1;
        p.fillRect(x,rect.y(),w,rect.height(),theme.m_clrShade);
        const int fill=qBound(0,qCeil((value*cells-i*step)*w/double(step)),w);
        if (fill>0) {
            p.fillRect(x,rect.y(),fill,rect.height(),theme.m_clrAccent);
        }
    }
}

class LevelBar final : public QAbstractButton {
    const Theme &theme;
    qint64 xp=0;
    bool failed=false;

    // 数字右对齐，进位或切换到错误提示时要同时擦除旧字形。
    QString counter() const {
        if (failed) {
            return QStringLiteral("!");
        }
        return level(xp)==cap?QStringLiteral("MAX"):QString::number(progress(xp))+"/1000";
    }
    QRect counterRect(const QString &text) const {
        const int w=textWidth(text,2);
        return {width()-w-4,5,w,10};
    }
    QRect trackRect() const {
        return {22,20,width()-26,7};
    }
public:
    LevelBar(QWidget *parent,const Theme &palette):QAbstractButton(parent),theme(palette) {
        setFixedSize(188,32);
        setCursor(Qt::PointingHandCursor);
        setAccessibleName("写作等级与成就");
        hide();
    }
    void setValue(qint64 value,bool error=false) {
        const bool initial=accessibleDescription().isEmpty();
        if (!initial&&xp==value&&failed==error) {
            return;
        }
        const auto previous=xp;
        const auto oldText=counter();
        xp=value;
        failed=error;
        const auto label=QString("Lv.%1  ·  累计 %2 XP").arg(level(xp)).arg(xp);
        setAccessibleDescription(label);
        setToolTip(error?"经验待保存，正在重试":label+"  ·  查看成就");
        // 普通输入只更新数字和进度格。满级后累计经验仍写入提示，画面可以复用。
        if (initial||level(previous)!=level(xp)) {
            update();
            return;
        }
        QRegion dirty;
        const auto text=counter();
        if (text!=oldText) {
            dirty+=counterRect(oldText).united(counterRect(text)).adjusted(-1,-1,1,1);
        }
        const int from=progress(previous);
        const int to=progress(xp);
        if (from!=to) {
            const auto track=trackRect();
            const int cells=barCells(track);
            const int left=qMin(from,to)*cells/step;
            const int right=(qMax(from,to)*cells+step-1)/step;
            const int x=track.left()+left*track.width()/cells;
            const int end=track.left()+right*track.width()/cells;
            dirty+=QRect(x,track.top(),end-x,track.height()).adjusted(-1,-1,1,1);
        }
        if (!dirty.isEmpty()) {
            update(dirty);
        }
    }
    void paintEvent(QPaintEvent *event) override {
        QPainter p(this);
        p.fillRect(rect(),theme.m_clrPanel);
        const auto &area=event->region();
        const auto number="Lv."+QString::number(level(xp));
        if (area.intersects(QRect(2,7,14,18))||area.intersects(QRect(22,5,textWidth(number,2),10))) {
            auto bolt=Sprite("....###/...###./..###../.###.../#######/...###./..###../.###.../##.....",theme.m_clrAccent,theme.m_clrInk);
            p.drawPixmap(2,7,bolt);
            pixels(p,number,22,5,2,theme.m_clrAccent);
        }
        const auto text=counter();
        const auto box=counterRect(text);
        if (area.intersects(box)) {
            pixels(p,text,box.left(),box.top(),2,theme.m_clrInk);
        }
        if (area.intersects(trackRect())) {
            drawBar(p,trackRect(),xp,theme);
        }
    }
};

class Firefall final : public QWidget {
    struct Star {
        double x,delay,duration,drift;
        int unit;
    };
    QList<Star> stars;
    const Theme &theme;
    QTimer animation;
    QElapsedTimer clock;
    QString label;
    int award=-1;
    QQueue<QPair<int,int>> waiting;
    QRegion previous;
    double frameTime=0;
    QRect starRect(const Star &s) const {
        const double t=(frameTime-s.delay)/s.duration;
        if (t<0||t>1) {
            return {};
        }
        const int edge=s.unit*7;
        return {int(s.x*width()+s.drift*std::sin(5*t)),int((height()+edge)*(.65*t+.35*t*t))-edge,edge,edge};
    }
    QRect badgeRect() const {
        return {(width()-264)/2,qMin(90,height()/9),264,66};
    }

    // 升级和成就按队列逐个展示。星星分散在各列并错开下落时间。
    void begin() {
        if (waiting.isEmpty()||parentWidget()->isMinimized()) {
            reset();
            return;
        }
        const auto [rank,medal]=waiting.dequeue();
        label=medal<0?"LV."+QString::number(rank):names.value(medal);
        award=medal;
        setGeometry(parentWidget()->screen()->geometry());
        stars.clear();
        auto random=QRandomGenerator::global();
        const int count=qMin(38,10+int(4*std::log2(qMax(1,rank))));
        for (int i=0;i<count;++i) {
            stars.append(Star{(i+.14+random->generateDouble()*.72)/count,
                random->generateDouble()*.68,1.42+random->generateDouble()*.72,
                random->generateDouble()*36.-18.,random->bounded(2,5)});
        }
        previous=QRegion();
        frameTime=0;
        clock.restart();
        animation.start(24);
        show();
        update();
    }
public:
    Firefall(QWidget *parent,const Theme &palette):QWidget(parent,Qt::Tool|Qt::FramelessWindowHint|
        Qt::WindowTransparentForInput|Qt::WindowDoesNotAcceptFocus),theme(palette) {
        setAttribute(Qt::WA_TranslucentBackground);
        setAttribute(Qt::WA_ShowWithoutActivating);
        setAttribute(Qt::WA_TransparentForMouseEvents);
#ifdef PINE_CHECK
        setAttribute(Qt::WA_DontShowOnScreen);
#endif
        connect(&animation,&QTimer::timeout,this,[this](){
            if (clock.elapsed()>2880) {
                begin();
            } else if (!parentWidget()->isActiveWindow() && !QApplication::activeModalWidget()) {
                reset();
            } else {
                QRegion changed(badgeRect().adjusted(-1,-1,1,1));
                frameTime=clock.elapsed()/1000.;
                for (const Star &s:stars) {
                    changed+=starRect(s);
                }
                // 两帧区域取并集，擦掉星星原来的位置。
                update(previous|changed);
                previous=changed;
            }
        });
    }
    void reset() {
        animation.stop();
        waiting.clear();
        hide();
    }
    void notify(int rank,int medal=-1) {
        if (parentWidget()->isMinimized()||!parentWidget()->isVisible()) {
            return;
        }
        waiting.enqueue({rank,medal});
        if (!animation.isActive()) {
            begin();
        }
    }
    void paintEvent(QPaintEvent *) override {
        if (!clock.isValid()) {
            return;
        }
        QPainter p(this);
        const double elapsed=clock.elapsed()/1000.;
        const QString star="...#.../...#.../..###../#######/..###../...#.../...#...";
        for (const Star &s:stars) {
            const auto point=starRect(s);
            if (point.isEmpty()) {
                continue;
            }
            const int unit=s.unit;
            const int x=point.x(),y=point.y();
            p.setOpacity(.76);
            for (int i=0;i<star.size();++i) {
                if (star[i]=='#') {
                    p.fillRect(x+i%8*unit,y+i/8*unit,unit,unit,i==27?QColor("#fff4bd"):QColor("#efb74b"));
                }
            }
        }
        p.setOpacity(qBound(0.,(2.4-elapsed)*2.,1.));
        p.setRenderHint(QPainter::Antialiasing);
        const auto badge=badgeRect();
        p.setPen(Qt::NoPen);
        p.setBrush(theme.m_clrAccent);
        p.drawRoundedRect(badge,12,12);
        if (award<0) {
            pixels(p,label,(width()-textWidth(label,6))/2,badge.top()+18,6,theme.m_clrPaper);
        } else {
            p.drawPixmap(badge.x()+20,badge.y()+17,Sprite(badges().value(award).trimmed(),theme.m_clrPaper,theme.m_clrPanel,4));
            p.setPen(theme.m_clrPaper);
            p.setFont(smoothFont(QFont(DesktopPlatform::defaults().textFont,12,QFont::Bold)));
            p.drawText(badge.adjusted(64,0,-6,0),Qt::AlignVCenter,"达成成就  ·  "+label);
        }
    }
};
}