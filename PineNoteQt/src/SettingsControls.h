#pragma once
#include "Chrome.h"

// 选项标题优先使用字体自带的粗体轮廓，缩放时保留中文笔画间隙。
inline void styleSettingTitle(QWidget *widget,const QString &name="fieldLabel") {
    widget->setObjectName(name);
    QFont face(DesktopPlatform::defaults().textFont);
    face.setWeight(QFont::Bold);
    face.setPointSizeF(11.5);
    widget->setFont(smoothFont(face));
}

class SettingSwitch : public QPushButton {
    const Theme &theme;
    QString detail;
    QFont detailFont() const {
        auto face=font();
        face.setPointSizeF(9.5);
        face.setWeight(QFont::Normal);
        return face;
    }
    static int textWidth(int width) {
        return qMax(1,width-87);
    }
public:
    SettingSwitch(const QString &title,const QString &description,const Theme &colors,QWidget *parent)
        :QPushButton(title,parent),theme(colors),detail(description) {
        styleSettingTitle(this,"prefToggle");
        setCheckable(true);
        setAutoDefault(false);
        setAccessibleDescription(detail);
        setToolTip(detail);
        QSizePolicy policy(QSizePolicy::Expanding,QSizePolicy::Preferred);
        policy.setHeightForWidth(true);
        setSizePolicy(policy);
        setCursor(Qt::PointingHandCursor);
    }
    QSize sizeHint() const override { return {280,60}; }
    QSize minimumSizeHint() const override { return {210,60}; }
    int heightForWidth(int width) const override {
        // 较窄窗口也要完整显示可见范围、自动登录期限等说明。
        const auto area=QRect(0,0,textWidth(width),1000);
        const auto lines=QFontMetrics(detailFont()).boundingRect(area,Qt::TextWordWrap,detail).height();
        return qMax(60,30+lines+9);
    }
protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        auto panel=theme.m_clrPanel;
        if (underMouse()||isDown()) {
            panel=theme.m_clrShade;
        }
        p.setBrush(panel);
        p.setPen(hasFocus()?QPen(theme.m_clrAccent):QPen(Qt::NoPen));
        p.drawRoundedRect(rect().adjusted(1,1,-1,-1),9,9);
        p.setFont(font());
        p.setPen(theme.m_clrInk);
        const int available=textWidth(width());
        p.drawText(QRect(15,7,available,23),Qt::AlignVCenter,p.fontMetrics().elidedText(text(),Qt::ElideRight,available));
        p.setFont(detailFont());
        auto subtle=theme.m_clrInk;
        subtle.setAlpha(205);
        p.setPen(subtle);
        p.drawText(QRect(15,30,available,height()-37),Qt::TextWordWrap|Qt::AlignVCenter,detail);
        const QRect track(width()-56,(height()-20)/2,39,20);
        p.setPen(Qt::NoPen);
        p.setBrush(isChecked()?theme.m_clrAccent:theme.m_clrMuted);
        p.drawRoundedRect(track,8,8);
        p.setBrush(theme.m_clrPaper);
        const int left=track.left()+(isChecked()?22:3);
        p.drawRoundedRect(QRect(left,track.top()+3,14,14),4,4);
        if (isChecked()) {
            p.setRenderHint(QPainter::Antialiasing,false);
            for (const QPoint &pt:{QPoint(0,3),QPoint(2,5),QPoint(4,3),QPoint(6,1)}) {
                p.fillRect(track.left()+6+pt.x(),track.top()+6+pt.y(),2,2,theme.m_clrPaper);
            }
        }
    }
};

class ThemeChoice : public QToolButton {
    const Theme &theme;
    QColor paper,panel,ink,muted,accent;
public:
    ThemeChoice(const Theme &colors,const QString &name,const QString &palette,QWidget *parent)
        :QToolButton(parent),theme(colors) {
        setText(name);
        setAccessibleName(name);
        setObjectName("themeChoice");
        setCheckable(true);
        setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
        setCursor(Qt::PointingHandCursor);
        setFixedHeight(85);
        const auto values=palette.trimmed().split(' ',Qt::SkipEmptyParts);
        paper=QColor("#"+values.value(0));
        panel=QColor("#"+values.value(1));
        ink=QColor("#"+values.value(2));
        muted=QColor("#"+values.value(3));
        accent=QColor("#"+values.value(4));
    }
    QSize sizeHint() const override { return {70,85}; }
    QSize minimumSizeHint() const override { return {43,85}; }
protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setBrush(isChecked()||underMouse()?theme.m_clrShade:theme.m_clrPanel);
        p.setPen(isChecked()||hasFocus()?QPen(theme.m_clrAccent,1.5):QPen(Qt::NoPen));
        p.drawRoundedRect(rect().adjusted(1,1,-1,-1),9,9);
        const int w=qBound(35,width()-18,76);
        const QRect mini((width()-w)/2,10,w,43);
        p.setBrush(paper);
        p.setPen(QPen(muted,0.7));
        p.drawRoundedRect(mini,5,5);
        p.setRenderHint(QPainter::Antialiasing,false);
        const int x=mini.x()+5;
        const int top=mini.top()+6;
        const int rail=w/5;
        p.fillRect(x,top,rail,31,panel);
        p.fillRect(x+2,top+3,rail-4,4,accent);
        p.fillRect(x+2,top+11,rail-4,2,muted);
        const int column=x+rail+4;
        const int span=w-rail-14;
        p.fillRect(column,top+3,span*2/3,4,accent);
        p.fillRect(column,top+13,span,2,ink);
        p.fillRect(column,top+19,span*4/5,2,muted);
        p.fillRect(column,top+25,span/2,2,muted);
        p.setPen(isChecked()?theme.m_clrAccent:theme.m_clrInk);
        auto f=font();
        f.setWeight(isChecked()?QFont::Bold:QFont::Normal);
        p.setFont(isChecked()?smoothFont(f):f);
        p.drawText(QRect(0,54,width(),25),Qt::AlignCenter,text());
    }
};
