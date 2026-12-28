#pragma once
#include "Level.h"

class PineDialog final : public QDialog {
public:
    bool dismissedOutside=false;

    // 会话的查询和定时器由调用栈持有，窗口关闭后再释放，主界面仍能接收点击。
    void showUntilClosed() {
        QEventLoop loop;
        connect(this,&QDialog::finished,&loop,&QEventLoop::quit);
        qApp->installEventFilter(this);
        show();
        if (isVisible()) {
            loop.exec();
        }
        qApp->removeEventFilter(this);
    }

    // 嵌套资料窗先完成布局，按所属窗口定位，再置于聊天或账号窗口上方。
    void showProfile() {
        auto owner=parentWidget()->window();
        ensurePolished();
        layout()->activate();
        adjustSize();
        const auto area=owner->screen()->availableGeometry();
        auto pos=owner->frameGeometry().center()-rect().center();
        move(qBound(area.left(),pos.x(),qMax(area.left(),area.right()-width()+1)),
             qBound(area.top(),pos.y(),qMax(area.top(),area.bottom()-height()+1)));
        QTimer::singleShot(0,this,[this] {
            if (isVisible()&&!testAttribute(Qt::WA_DontShowOnScreen)) {
                raise();
                activateWindow();
            }
        });
        showUntilClosed();
    }

    QVBoxLayout *body;
    QWidget *bar;
    PineDialog(QWidget *parent,const Theme &colors,const QString &title):QDialog(parent) {
        setWindowFlags(Qt::Dialog|Qt::FramelessWindowHint);
#ifdef PINE_CHECK
        setAttribute(Qt::WA_DontShowOnScreen);
#endif
        new WindowOutline(this,14);
        setWindowTitle("PineNote · "+title);
        auto outer=new QVBoxLayout(this);
        outer->setContentsMargins(0,0,0,0);
        auto shell=new QFrame(this);
        shell->setObjectName("socialShell");
        outer->addWidget(shell);
        auto column=new QVBoxLayout(shell);
        column->setContentsMargins(2,2,2,2);
        column->setSpacing(0);
        bar=new QWidget(shell);
        bar->setObjectName("socialBar");

        auto row=new QHBoxLayout(bar);
        row->setContentsMargins(19,9,10,9);
        row->setSpacing(10);
        auto mark=new QLabel(bar);
        mark->setPixmap(Sprite("....#..../...###.../..#####../...###.../..#####../.#######./..#####../.#######./#########/....#..../....#....",colors.m_clrAccent,colors.m_clrMuted));
        row->addWidget(mark);
        auto heading=new QLabel(title,bar);
        heading->setTextFormat(Qt::PlainText);
        heading->setObjectName("socialHeading");
        row->addWidget(heading,1);
        auto close=new QToolButton(bar);
        close->setText("×");
        close->setAccessibleName("关闭");
        close->setFixedSize(33,32);
        connect(close,&QToolButton::clicked,this,&QDialog::reject);
        row->addWidget(close);
        column->addWidget(bar);
        body=new QVBoxLayout;
        body->setContentsMargins(22,12,22,21);
        body->setSpacing(13);
        column->addLayout(body,1);
    }
    // 无边框对话框只从标题栏发起系统拖动，保留内容区域的选择和点击。
    bool eventFilter(QObject *target,QEvent *event) override {
        if (isVisible()&&(event->type()==QEvent::MouseButtonPress||event->type()==QEvent::NonClientAreaMouseButtonPress)) {
            auto clicked=qobject_cast<QWidget*>(target);
            for (auto owner=parentWidget();clicked&&owner;owner=owner->window()->parentWidget()) {
                if (clicked->window()==owner->window()) {
                    dismissedOutside=true;
                    reject();
                    return false;
                }
            }
        }
        if (target==bar && event->type()==QEvent::MouseButtonPress &&
            static_cast<QMouseEvent*>(event)->button()==Qt::LeftButton && windowHandle()) {
            return windowHandle()->startSystemMove();
        }
        return false;
    }
};

inline void paintAvatar(QPainter *p,const QRect &avatar,const QString &name,const Theme &colors) {
    p->setPen(Qt::NoPen);
    p->setBrush(colors.m_clrPanel);
    p->drawRoundedRect(avatar,9,9);
    const auto seed=qHash(name);
    const int cell=avatar.width()/9;
    const int inset=(avatar.width()-5*cell)/2;
    for (int row=0;row<5;++row) {
        for (int col=0;col<5;++col) {
            if (seed & (size_t(1)<<(row*3+qMin(col,4-col)))) {
                p->fillRect(avatar.x()+inset+col*cell,avatar.y()+inset+row*cell,cell,cell,colors.m_clrAccent);
            }
        }
    }
}

inline QPixmap noteIcon(const Theme &theme,int unit=2) {
    return Sprite("########.../#......##../#......#.#./#......####/#.........#/#.+++++++.#/#.........#/#.+++++++.#/#.........#/#.++++....#/#.........#/###########",
        theme.m_clrAccent,theme.m_clrMuted,unit);
}

class ContactDelegate final : public QStyledItemDelegate {
    const Theme &colors;
    bool chat;
public:
    ContactDelegate(QObject *owner,const Theme &theme,bool recent):QStyledItemDelegate(owner),colors(theme),chat(recent) {}
    QSize sizeHint(const QStyleOptionViewItem &,const QModelIndex &) const override {
        return {120,57};
    }
    void paint(QPainter *p,const QStyleOptionViewItem &opt,const QModelIndex &index) const override {
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        const auto area=opt.rect.adjusted(1,2,-1,-2);
        const auto name=index.data(Qt::UserRole+1).toString();
        p->setPen(Qt::NoPen);
        p->setBrush(opt.state&(QStyle::State_MouseOver|QStyle::State_Selected)?colors.m_clrShade:colors.m_clrPaper);
        p->drawRoundedRect(area,9,9);
        const QRect avatar(area.left()+7,area.center().y()-17,34,34);
        paintAvatar(p,avatar,name,colors);
        int x=avatar.right()+10;
        int width=qMax(1,area.right()-x-6);
        int nameWidth=width;
        const int count=index.data(Qt::UserRole+3).toInt();
        if (chat&&count>0) {
            const auto label=count>99?QString("99+"):QString::number(count);
            auto badgeFont=opt.font;
            badgeFont.setPointSizeF(8);
            p->setFont(badgeFont);
            const int size=qMax(18,p->fontMetrics().horizontalAdvance(label)+10);
            const QRect badge(area.right()-size-7,area.top()+6,size,17);
            p->setBrush(QColor("#c64950"));
            p->drawRoundedRect(badge,8,8);
            p->setPen(Qt::white);
            p->drawText(badge,Qt::AlignCenter,label);
            nameWidth=qMax(1,width-size-6);
        }
        p->setPen(colors.m_clrInk);
        p->setFont(opt.font);
        p->drawText(QRect(x,area.top()+4,nameWidth,22),Qt::AlignVCenter,p->fontMetrics().elidedText(name,Qt::ElideRight,nameWidth));
        if (chat) {
            auto small=opt.font;
            small.setPointSizeF(9);
            p->setFont(small);
            p->setPen(colors.m_clrAccent);
            if (index.data(Qt::UserRole+5).toBool()) {
                p->drawPixmap(x,area.top()+29,noteIcon(colors,1));
                x+=16;
                width=qMax(1,width-16);
            }
            p->drawText(QRect(x,area.top()+25,width,21),Qt::AlignVCenter,p->fontMetrics().elidedText(index.data(Qt::UserRole+4).toString(),Qt::ElideRight,width));
        } else {
            const auto level="Lv."+index.data(Qt::UserRole+2).toString();
            Writing::pixels(*p,level,x,area.top()+31,2,colors.m_clrAccent);
            const int offset=Writing::textWidth(level,2)+10;
            const auto bio=index.data(Qt::UserRole+4).toString();
            if (!bio.isEmpty()&&width>offset+15) {
                auto small=opt.font;
                small.setPointSizeF(9);
                p->setFont(small);
                p->setPen(colors.m_clrAccent);
                p->drawText(QRect(x+offset,area.top()+25,width-offset,21),Qt::AlignVCenter,
                            p->fontMetrics().elidedText(bio,Qt::ElideRight,width-offset));
            }
        }
        p->restore();
    }
};

class PeopleDelegate final : public QStyledItemDelegate {
    const Theme &colors;
public:
    PeopleDelegate(QObject *parent,const Theme &theme):QStyledItemDelegate(parent),colors(theme) {}
    QSize sizeHint(const QStyleOptionViewItem &,const QModelIndex &) const override {
        return {280,66};
    }
    void paint(QPainter *p,const QStyleOptionViewItem &opt,const QModelIndex &index) const override {
        p->save();
        const auto area=opt.rect.adjusted(2,2,-2,-2);
        auto name=index.data(Qt::UserRole+2).toString();
        auto identity=index.data(Qt::UserRole+4).toString();
        auto action=index.data(Qt::UserRole+1).toString();
        const bool active=opt.state&(QStyle::State_MouseOver|QStyle::State_Selected);
        // 列表只转换显示文案，账号操作仍使用原始状态。
        const bool pending=action=="已申请";
        const bool invite=action=="申请"||action=="收到申请";
        if (action=="申请") {
            action="添加好友";
        } else if (action=="收到申请") {
            action="处理申请";
        } else if (action=="聊天") {
            action="发消息";
        }
        p->setRenderHint(QPainter::Antialiasing);
        p->setPen(Qt::NoPen);
        p->setBrush(active?colors.m_clrShade:colors.m_clrPaper);
        p->drawRoundedRect(area,9,9);
        const auto avatar=QRect(area.left()+10,area.center().y()-19,38,38);
        paintAvatar(p,avatar,name,colors);
        const int x=avatar.right()+13;
        auto font=opt.font;
        font.setBold(true);
        p->setFont(font);
        p->setPen(colors.m_clrInk);
        const auto rank=index.data(Qt::UserRole+5).toInt();
        const auto display=p->fontMetrics().elidedText(name,Qt::ElideRight,area.width()-(rank?245:165));
        p->drawText(QRect(x,area.y()+8,area.width()-165,23),Qt::AlignVCenter,display);
        if (rank) {
            const auto label="Lv."+QString::number(rank);
            const int left=x+p->fontMetrics().horizontalAdvance(display)+10;
            p->fillRect(left,area.y()+10,Writing::textWidth(label,2)+10,18,colors.m_clrAccent);
            Writing::pixels(*p,label,left+5,area.y()+14,2,colors.m_clrPaper);
        }
        font.setBold(false);
        font.setPointSizeF(9.5);
        p->setFont(font);
        p->setPen(colors.m_clrAccent);
        p->drawText(QRect(x,area.y()+31,area.width()-165,21),Qt::AlignVCenter,p->fontMetrics().elidedText(identity,Qt::ElideRight,area.width()-165));
        QRect button(area.right()-94,area.center().y()-15,84,31);
        p->setPen(Qt::NoPen);
        p->setBrush(invite?colors.m_clrAccent:colors.m_clrPanel);
        p->drawRoundedRect(button,7,7);
        p->setPen(invite?colors.m_clrPaper:pending?colors.m_clrMuted:colors.m_clrAccent);
        p->drawText(button,Qt::AlignCenter,action);
        p->restore();
    }
};

// 文件卡片和普通消息共用头像、时间。按钮由 Qt 处理焦点、悬停和点击。
class NoteCard final : public QWidget {
    bool mine;
    QString name;
    QString sizeLabel;
    const Theme &theme;
    QRect bubble() const {
        const int w=qBound(0,width()-70,314);
        return QRect(mine?width()-56-w:56,29,w,height()-35);
    }
    void resizeEvent(QResizeEvent *event) override {
        QWidget::resizeEvent(event);
        const auto rect=bubble();
        view->move(rect.right()-view->width()-11,rect.center().y()-view->height()/2);
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const auto rect=bubble();
        p.setPen(Qt::NoPen);
        p.setBrush(theme.m_clrPaper);
        p.drawRoundedRect(rect,10,10);
        const auto center=rect.center().y();
        p.setBrush(theme.m_clrShade);
        p.drawRoundedRect(QRect(rect.left()+11,center-19,38,38),7,7);
        p.drawPixmap(rect.left()+19,center-12,noteIcon(theme));
        const int x=rect.left()+60;
        const int room=qMax(1,view->x()-x-8);
        auto face=font();
        face.setBold(true);
        p.setFont(smoothFont(face));
        p.setPen(theme.m_clrInk);
        p.drawText(QRect(x,center-21,room,22),Qt::AlignVCenter,p.fontMetrics().elidedText(name,Qt::ElideMiddle,room));
        face.setBold(false);
        face.setPointSizeF(9);
        p.setFont(face);
        p.setPen(theme.m_clrAccent);
        p.drawText(QRect(x,center+2,room,19),Qt::AlignVCenter,sizeLabel);
    }
public:
    QPushButton *view;
    NoteCard(bool sent,const QString &file,const QString &size,const Theme &colors):
        mine(sent),name(file),sizeLabel(size),theme(colors) {
        setObjectName("noteCard");
        setToolTip(name.toHtmlEscaped()+" · 只读");
        view=new QPushButton("查看",this);
        view->setObjectName("viewNote");
        view->setAccessibleName("查看只读笔记 "+name);
        view->setAutoDefault(false);
        view->setCursor(Qt::PointingHandCursor);
        view->setFixedSize(58,30);
    }
};

class MessageDelegate final : public QStyledItemDelegate {
    const Theme &colors;
    QListWidget *list;
    // 气泡测高和绘制共用换行宽度，连续英文或网址也要留在可见区域内。
    QRect textBounds(const QStyleOptionViewItem &opt,const QModelIndex &index) const {
        const int width=qMax(128,list->viewport()->width()*3/4-32);
        return QFontMetrics(opt.font).boundingRect(QRect(0,0,width,100000),Qt::TextWrapAnywhere|Qt::AlignLeft,index.data().toString());
    }
public:
    MessageDelegate(QListWidget *parent,const Theme &theme):QStyledItemDelegate(parent),colors(theme),list(parent) {}
    QSize sizeHint(const QStyleOptionViewItem &opt,const QModelIndex &index) const override {
        if (index.data(Qt::UserRole+4).toBool()) {
            return {100,101};
        }
        return {100,textBounds(opt,index).height()+56};
    }
    void paint(QPainter *p,const QStyleOptionViewItem &opt,const QModelIndex &index) const override {
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        auto area=opt.rect.adjusted(14,6,-14,-6);
        const bool mine=index.data(Qt::UserRole).toBool();
        const int edge=mine?area.right()-32:area.left();
        paintAvatar(p,QRect(edge,area.top()+19,33,33),index.data(Qt::UserRole+3).toString(),colors);
        area.adjust(mine?0:42,0,mine?-42:0,0);
        auto meta=opt.font;
        meta.setPointSizeF(9.);
        p->setFont(meta);
        p->setPen(colors.m_clrAccent);
        const auto label=p->fontMetrics().elidedText(index.data(Qt::UserRole+1).toString(),Qt::ElideMiddle,area.width());
        p->drawText(area,Qt::AlignTop|(mine?Qt::AlignRight:Qt::AlignLeft),label);
        if (index.data(Qt::UserRole+4).toBool()) {
            p->restore();
            return;
        }
        int w=qMin(area.width(),textBounds(opt,index).width()+30);
        QRect bubble(mine?area.right()-w+1:area.left(),area.top()+23,w,area.height()-23);
        p->setBrush(mine?colors.m_clrAccent:colors.m_clrPaper);
        p->setPen(Qt::NoPen);
        p->drawRoundedRect(bubble,10,10);
        p->setFont(opt.font);
        p->setPen(mine?colors.m_clrPaper:colors.m_clrInk);
        p->drawText(bubble.adjusted(13,6,-13,-6),Qt::TextWrapAnywhere|Qt::AlignLeft|Qt::AlignVCenter,index.data().toString());
        p->restore();
    }
};