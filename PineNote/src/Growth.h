#pragma once
#include "Level.h"
#include "Panels.h"
#include "LocalUsers.h"

namespace Writing {
class Growth : public QObject {
    LocalUsers &store;
    const Theme &theme;
    LevelBar *bar;
    Firefall *animation;
    qint64 user=0;
    QString runId;
    qint64 base=0,typed=0,confirmed=0,inFlight=0;
    int flags=0;
    QTimer saving;
    QFuture<bool> write;
    bool failed=false;

    void startWrite() {
        if (user<=0||inFlight||typed==confirmed) {
            return;
        }
        inFlight=typed;
        // 每次登录使用独立 run_id，重试覆盖本轮最大值，避免重新计数。
        write=QtConcurrent::run([uid=user,run=runId,count=inFlight]() {
            LocalUsers db;
            if (!db.Open()) {
                return false;
            }
            return db.Run("INSERT INTO typing_runs(uid,run_id,typed) VALUES(?,?,?) "
                "ON CONFLICT(uid,run_id) DO UPDATE SET typed=max(typed,excluded.typed)",{uid,run,count}).isActive();
        });
    }
    // 异步落盘只确认启动写入时的计数，写入期间新增加的经验留给下一批。
    void collect() {
        if (inFlight&&write.isFinished()) {
            failed=!write.result();
            if (!failed) {
                confirmed=inFlight;
            }
            inFlight=0;
            bar->setValue(xp(),failed);
        }
    }
    void announce(qint64 previous,int oldFlags) {
        if (level(previous)<level(xp())) {
            animation->notify(level(xp()));
        }
        for (int i=0;i<names.size();++i) {
            if (!earned(i,previous,oldFlags)&&earned(i,xp(),flags)) {
                animation->notify(level(xp()),i);
            }
        }
    }
    bool eventFilter(QObject *obj,QEvent *event) override {
        if (event->type()==QEvent::Resize) {
            bar->setVisible(user>0&&static_cast<QWidget*>(obj)->width()>=760);
        }
        return false;
    }
public:
    Growth(LocalUsers &db,const Theme &palette,QMainWindow *window):
        store(db),theme(palette),bar(new LevelBar(window,palette)),animation(new Firefall(window,palette)) {
        window->statusBar()->addWidget(bar);
        window->installEventFilter(this);
        connect(bar,&QAbstractButton::clicked,this,[this](){ showAchievements(); });
        connect(&saving,&QTimer::timeout,this,[this]() {
            collect();
            if (!inFlight&&typed==confirmed) {
                saving.stop();
            } else {
                startWrite();
            }
        });
    }
    qint64 xp() const {
        return base+typed;
    }
    void login() {
        user=store.m_iUser;
        runId=QUuid::createUuid().toString(QUuid::WithoutBraces);
        base=0;
        typed=0;
        confirmed=0;
        flags=0;
        failed=false;
        synchronize(false);
        bar->setVisible(user>0&&bar->window()->width()>=760);
    }
    // 其他窗口的记录计入基线，当前会话的输入始终从内存取，避免重复累加。
    void synchronize(bool celebrate=true) {
        if (user<=0||store.m_iUser!=user) {
            return;
        }
        auto row=store.Run("SELECT coalesce(sum(typed),0),coalesce((SELECT flags FROM social_awards WHERE uid=?),0) "
            "FROM typing_runs WHERE uid=? AND run_id<>?",{user,user,runId});
        if (row.next()) {
            const auto previous=xp();
            const int oldFlags=flags;
            base=qMax<qint64>(0,row.value(0).toLongLong());
            flags=row.value(1).toInt();
            if (celebrate) {
                announce(previous,oldFlags);
            }
            bar->setValue(xp(),failed);
        }
    }
    void credit(int count) {
        if (!user||user!=store.m_iUser||count<=0) {
            return;
        }
        const auto before=xp();
        typed+=count;
        bar->setValue(xp(),failed);
        announce(before,flags);
        if (!saving.isActive()) {
            saving.start(850);
        }
    }
    // 退出前先等未完成的写入，必要时再补上最后一批。失败时让窗口保持打开。
    bool flush() {
        for (int i=0;i<2&&confirmed!=typed;++i) {
            startWrite();
            write.waitForFinished();
            collect();
        }
        return confirmed==typed;
    }
    bool logout() {
        if (!flush()) {
            return false;
        }
        saving.stop();
        animation->reset();
        user=0;
        bar->hide();
        return true;
    }

    void showAchievements() {
        if (!user) {
            return;
        }
        synchronize();
        PineDialog panel(bar->window(),theme,"写作成就");
        panel.setFixedSize(572,505);
        auto summary=new QHBoxLayout;
        auto rank=new QLabel(QString("Lv.%1    %2").arg(level(xp())).arg(store.m_strNick),&panel);
        rank->setTextFormat(Qt::PlainText);
        rank->setObjectName("heading");
        summary->addWidget(rank,1);
        int count=0;
        for (int i=0;i<names.size();++i) {
            count+=earned(i,xp(),flags);
        }
        auto total=new QLabel(QString("累计 %1 XP     ·     成就 %2 / 14").arg(QLocale(QLocale::English).toString(xp())).arg(count),&panel);
        summary->addWidget(total);
        panel.body->addLayout(summary);
        QPixmap progressImage(524,13);
        progressImage.fill(Qt::transparent);
        QPainter painter(&progressImage);
        drawBar(painter,progressImage.rect(),xp(),theme);
        painter.end();
        auto track=new QLabel(&panel);
        track->setPixmap(progressImage);
        panel.body->addWidget(track);
        auto remaining=new QLabel(level(xp())==cap?"已达到最高等级":QString("再输入 %1 字升到 Lv.%2").arg(step-progress(xp())).arg(level(xp())+1),&panel);
        panel.body->addWidget(remaining);
        auto tabs=new QTabBar(&panel);
        tabs->setObjectName("socialTabs");
        tabs->setDrawBase(false);
        auto pages=new QStackedWidget(&panel);
        panel.body->addWidget(tabs);
        panel.body->addWidget(pages,1);
        for (int page=0;page<3;++page) {
            tabs->addTab(QStringList{"基础","进阶","社交"}[page]);
            auto sheet=new QWidget(pages);
            auto grid=new QGridLayout(sheet);
            grid->setContentsMargins(0,0,0,0);
            grid->setSpacing(9);
            pages->addWidget(sheet);
            for (int i=page*6;i<qMin(page*6+6,int(names.size()));++i) {
                const bool active=earned(i,xp(),flags);
                auto tile=new QFrame(sheet);
                tile->setObjectName(active?"medalOn":"medalOff");
                tile->setAccessibleName(names[i]+(active?" 已解锁":" 未解锁"));
                tile->setFixedHeight(70);
                auto row=new QHBoxLayout(tile);
                row->setContentsMargins(12,8,8,8);
                row->setSpacing(11);
                auto stamp=new QLabel(tile);
                stamp->setFixedSize(42,42);
                stamp->setAlignment(Qt::AlignCenter);
                stamp->setObjectName(active?"stampOn":"stampOff");
                stamp->setPixmap(Sprite(badges().value(i).trimmed(),active?theme.m_clrPaper:theme.m_clrMuted,theme.m_clrInk,3));
                row->addWidget(stamp);
                auto caption=new QVBoxLayout;
                caption->setSpacing(1);
                auto name=new QLabel(names[i],tile);
                name->setObjectName(active?"heading":"locked");
                caption->addWidget(name);
                auto description=new QLabel(detail(i,xp()),tile);
                description->setObjectName("helper");
                caption->addWidget(description);
                row->addLayout(caption,1);
                grid->addWidget(tile,(i%6)/2,i%2);
            }
            grid->setRowStretch(3,1);
        }
        auto note=new QLabel(failed?"经验待同步，正在重试":"正文每输入一个非空白字符获得 1 XP，粘贴不计入。",&panel);
        note->setObjectName("helper");
        panel.body->addWidget(note);
        connect(tabs,&QTabBar::currentChanged,pages,&QStackedWidget::setCurrentIndex);
        panel.showUntilClosed();
    }
};
}