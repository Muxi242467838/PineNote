#pragma once
#include "Panels.h"
#include "Chrome.h"

class PersonBanner final : public QWidget {
    const Theme &theme;
    QString name;
    QString description;
    int level=0;

public:
    PersonBanner(QWidget *parent,const Theme &colors):QWidget(parent),theme(colors) {
        setMinimumWidth(170);
        setFixedHeight(54);
        setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
    }

    void setPerson(const QString &nick,const QString &info,int rank) {
        if (name==nick&&description==info&&level==rank) {
            return;
        }
        name=nick;
        description=info;
        level=rank;
        setAccessibleName(name+"  "+description);
        setToolTip((name+"  "+description).toHtmlEscaped());
        update();
    }

    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        paintAvatar(&p,QRect(0,4,46,46),name,theme);
        const int left=58;
        auto strong=font();
        strong.setBold(true);
        strong.setPointSizeF(11.5);
        p.setFont(strong);
        p.setPen(theme.m_clrInk);
        const auto badge="Lv."+QString::number(level);
        const int badgeWidth=level>0?Writing::textWidth(badge,2)+10:0;
        const int available=qMax(1,width()-left-badgeWidth-10);
        const auto shortName=p.fontMetrics().elidedText(name,Qt::ElideRight,available);
        p.drawText(QRect(left,1,available,26),Qt::AlignLeft|Qt::AlignVCenter,shortName);
        if (level>0) {
            const int x=left+p.fontMetrics().horizontalAdvance(shortName)+9;
            p.fillRect(x,5,badgeWidth,18,theme.m_clrAccent);
            Writing::pixels(p,badge,x+5,9,2,theme.m_clrPaper);
        }
        auto small=font();
        small.setPointSizeF(9.5);
        p.setFont(small);
        p.setPen(theme.m_clrAccent);
        p.drawText(QRect(left,28,width()-left,23),Qt::AlignLeft|Qt::AlignVCenter,
                   p.fontMetrics().elidedText(description,Qt::ElideRight,width()-left));
    }
};

enum class PeerAction { None,Accept,Decline,Remove };

inline PeerAction inspectPeer(QWidget *parent,const Theme &theme,const QString &name,const QString &identity,
                              const QString &bio,const int &level,bool incoming) {
    PineDialog card(parent,theme,incoming?"好友申请":"好友资料");
    card.setFixedWidth(428);
    auto banner=new PersonBanner(&card,theme);
    banner->setPerson(name,identity,level);
    card.body->addWidget(banner);
    auto hint=new QLabel(&card);
    hint->setObjectName("presence");
    // 好友简介按纯文本显示，保留对方输入的尖括号和链接文字。
    hint->setTextFormat(Qt::PlainText);
    hint->setTextInteractionFlags(Qt::TextSelectableByMouse);
    hint->setWordWrap(true);
    hint->setText(incoming?"对方想添加你为好友。请核对上方身份信息，确认后即可互发消息。":
                  bio.isEmpty()?"暂无个性签名":"个性签名\n"+bio);
    card.body->addWidget(hint);
    auto row=new QHBoxLayout;
    auto cancel=new QPushButton(incoming?"稍后处理":"关闭",&card);
    auto other=new QPushButton(incoming?"拒绝":"删除好友",&card);
    auto ok=new QPushButton(incoming?"同意申请":"确认删除",&card);
    cancel->setAutoDefault(false);
    other->setAutoDefault(false);
    ok->setAutoDefault(false);
    ok->setObjectName(incoming?"primary":"danger");
    other->setObjectName("linkDanger");
    ok->setVisible(incoming);
    row->addWidget(other);
    row->addStretch();
    row->addWidget(cancel);
    row->addWidget(ok);
    card.body->addLayout(row);
    PeerAction result=PeerAction::None;
    QObject::connect(cancel,&QPushButton::clicked,&card,&QDialog::reject);
    QObject::connect(other,&QPushButton::clicked,&card,[&]() {
        if (incoming) {
            result=PeerAction::Decline;
            card.accept();
            return;
        }
        // 删除好友需要再次明确点击确认，默认焦点留在取消按钮。
        other->hide();
        hint->setText("删除后将停止互发消息，未送达的消息也会停止发送。已保存的聊天记录不会被清除。");
        ok->show();
        cancel->setText("取消");
        cancel->setFocus();
    });
    QObject::connect(ok,&QPushButton::clicked,&card,[&]() {
        result=incoming?PeerAction::Accept:PeerAction::Remove;
        card.accept();
    });
    // 聊天窗口会刷新昵称和签名，打开的资料卡也跟随变化，不覆盖删除确认。
    QTimer refresh;
    if (!incoming) {
        QObject::connect(&refresh,&QTimer::timeout,&card,[&] {
            if (other->isHidden()) {
                return;
            }
            const auto text=bio.isEmpty()?QString("暂无个性签名"):"个性签名\n"+bio;
            if (hint->text()!=text) {
                hint->setText(text);
                card.adjustSize();
            }
            banner->setPerson(name,identity,level);
        });
        refresh.start(1000);
    }
    card.showProfile();
    return result;
}
