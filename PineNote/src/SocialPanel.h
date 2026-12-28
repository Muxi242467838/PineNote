// Copyright (c) 2026 zaxen
// 本机身份、好友管理与聊天界面。
#ifndef _PINENOTE_SOCIALPANEL_H_
#define _PINENOTE_SOCIALPANEL_H_
#include "Growth.h"
#include "PeerDialogs.h"
#include "LoginTicket.h"
#include "Preferences.h"
#include "ShareDialogs.h"
#include "Sidebar.h"

class SocialPanel : public QObject
{
    Theme &colors;
    LocalUsers m_objStore;
    Preferences &prefs;
    LoginTicket ticket{m_objStore};
    Writing::Growth growth;
    Nearby m_objLan{m_objStore};
    Sidebar *m_pSide;
    QPushButton *m_pTop;
    QPushButton *m_pBottom;
    QTimer m_objPoll;
    qint64 m_iVersion=-1;
    QHash<QPair<qint64,qint64>,QString> chatDrafts;

    // 登录、注册和原版账号验证共用一个窗口，只有验证成功才切换当前用户。
    void Login()
    {
        PineDialog objDialog(m_pSide,colors,"PineNote   /   账号");
        objDialog.setWindowTitle("PineNote · 本机账号");
        objDialog.setFixedWidth(480);
        auto *pBox=objDialog.body;
        pBox->setContentsMargins(28,12,28,26);
        pBox->setSpacing(12);
        auto *pTabs=new QTabBar(&objDialog);
        pTabs->setDrawBase(false);
        pTabs->setExpanding(true);
        pTabs->setObjectName("socialTabs");
        pTabs->addTab("登录");
        pTabs->addTab("注册");
        pTabs->addTab("原版账号");
        pBox->addWidget(pTabs);
        auto *pLogin=new QLineEdit(&objDialog);
        pLogin->setPlaceholderText("账号   3–32 位，字母开头");
        auto *pPassword=new QLineEdit(&objDialog);
        pPassword->setEchoMode(QLineEdit::Password);
        pPassword->setPlaceholderText("密码   8–128 位");
        auto *pNick=new QLineEdit(&objDialog);
        pNick->setPlaceholderText("昵称   1–20 字");
        pNick->hide();
        pBox->addWidget(new QLabel("账号",&objDialog));
        pBox->addWidget(pLogin);
        pBox->addWidget(new QLabel("密码",&objDialog));
        pBox->addWidget(pPassword);
        pBox->addWidget(pNick);
        auto *pDiscover=new QCheckBox("局域网自动发现（同网设备可见昵称和短码）",&objDialog);
        auto remember=new QCheckBox("自动登录 30 天",&objDialog);
        remember->setChecked(prefs.m_bRemember);
        pBox->addWidget(remember);
        pDiscover->setChecked(prefs.m_bPresence);
        pBox->addWidget(pDiscover);
        auto *pNote=new QLabel("已有旧版账号请选「原版账号」，在原电脑登录。",&objDialog);
        pNote->setObjectName("helper");
        pNote->setWordWrap(true);
        pBox->addWidget(pNote);
        auto *pGo=new QPushButton("登录 PineNote",&objDialog);
        pGo->setObjectName("primary");
        pGo->setDefault(true);
        pBox->addWidget(pGo);
        connect(pTabs,&QTabBar::currentChanged,&objDialog,[pGo,pNick,pNote](int _nIndex)
        {
            pNote->setText(_nIndex==2?"在原电脑上验证旧账号，不修改旧版数据。":_nIndex==1?"新账号会保存在当前电脑上。":"登录本机账号，或选择「原版账号」沿用旧版身份。");
            pNick->setVisible(_nIndex==1);
            pGo->setText(_nIndex==1?"注册并登录":"登录 PineNote");
        });
        using Result=std::tuple<qint64,QString,QString>;
        QFutureWatcher<Result> objWatch;
        connect(pGo,&QPushButton::clicked,&objDialog,[&]()
        {
            objDialog.setEnabled(false);
            pNote->setText("正在验证本机账号…");
            const bool c_bNew=pTabs->currentIndex()==1;
            const bool c_bOld=pTabs->currentIndex()==2;
            // 后台验证使用独立数据库连接，只把身份和错误信息带回界面线程。
            objWatch.setFuture(QtConcurrent::run([strLogin=pLogin->text(),strPassword=pPassword->text(),strNick=pNick->text(),c_bNew,c_bOld]()
            {
                LocalUsers objWorker;
                if (c_bOld)
                {
                    const auto c_strDir=qEnvironmentVariable("PINE_DATA",QDir(qEnvironmentVariable("LOCALAPPDATA")).filePath("PineNote/accounts"));
                    objWorker.Legacy(strLogin,strPassword,QDir(c_strDir).filePath("pine.db"));
                }
                else
                {
                    objWorker.Authenticate(strLogin,strPassword,strNick,c_bNew);
                }
                return Result(objWorker.m_iUser,objWorker.m_strNick,objWorker.m_strError);
            }));
            pPassword->clear();
        });
        connect(&objWatch,&QFutureWatcher<Result>::finished,&objDialog,[&]()
        {
            objDialog.setEnabled(true);
            const auto [iId,strName,strError]=objWatch.result();
            if (iId<=0||!m_objStore.Open())
            {
                pNote->setText(strError.isEmpty()?"无法打开账号库":strError);
                return;
            }
            m_objStore.m_iUser=iId;
            m_objStore.m_strNick=strName;
            growth.login();
            prefs.m_bRemember=remember->isChecked();
            prefs.m_bPresence=pDiscover->isChecked();
            if (!prefs.Save()||(prefs.m_bRemember&&!ticket.remember())) {
                QMessageBox::information(&objDialog,"PineNote","登录成功，但未能保存自动登录设置。");
            }
            if (pDiscover->isChecked()&&!m_objLan.Start())
            {
                QMessageBox::information(&objDialog,"PineNote","未能加入局域网，请检查网卡或防火墙后重新登录。本机功能仍可使用。");
            }
            objDialog.accept();
        });
        objDialog.showUntilClosed();
        Refresh();
    }

    // 会话固定打开时的双方身份，翻页和新消息都使用同一对账号。
    void Chat(qint64 _iPeer,const QString &_strName)
    {
        const auto c_iMe=m_objStore.m_iUser;
        if (c_iMe<=0||_iPeer<=0||_iPeer==c_iMe)
        {
            return;
        }
        PineDialog objChat(m_pSide,colors,"好友消息");
        objChat.setWindowTitle("PineNote · "+_strName);
        objChat.resize(556,582);
        objChat.setMinimumSize(402,380);
        ResizeEdge::install(&objChat);
        auto *pBox=objChat.body;
        auto head=new QHBoxLayout;
        auto banner=new PersonBanner(&objChat,colors);
        head->addWidget(banner,1);
        auto details=new QPushButton("好友资料",&objChat);
        details->setAutoDefault(false);
        head->addWidget(details);
        pBox->addLayout(head);
        auto older=new QPushButton("查看更早的消息",&objChat);
        older->setAutoDefault(false);
        older->hide();
        pBox->addWidget(older);
        auto *pHistory=new QListWidget(&objChat);
        pHistory->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(pHistory,&QListWidget::customContextMenuRequested,&objChat,[pHistory](const QPoint &point){
            auto item=pHistory->itemAt(point);
            if (!item) {
                return;
            }
            const auto text=item->text();
            QMenu menu(pHistory);
            auto copy=menu.addAction("复制消息");
            if (menu.exec(pHistory->viewport()->mapToGlobal(point))==copy) {
                QApplication::clipboard()->setText(text);
            }
        });
        pHistory->setObjectName("conversation");
        pHistory->setItemDelegate(new MessageDelegate(pHistory,colors));
        pHistory->setSelectionMode(QAbstractItemView::NoSelection);
        pHistory->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        pHistory->setWordWrap(true);
        pHistory->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        pBox->addWidget(pHistory,1);
        auto *pRow=new QHBoxLayout();
        pBox->addLayout(pRow);
        auto *pBody=new QLineEdit(&objChat);
        pBody->setObjectName("messageInput");
        pBody->setMaxLength(1000);
        pBody->setPlaceholderText("输入消息，回车发送");
        pRow->addWidget(pBody,1);
        auto *pSend=new QPushButton("发送",&objChat);
        pSend->setEnabled(false);
        connect(pBody,&QLineEdit::textChanged,pSend,[pSend](const QString &text){
            pSend->setEnabled(!text.trimmed().isEmpty());
        });
        const auto conversation=qMakePair(c_iMe,_iPeer);
        pBody->setText(chatDrafts.take(conversation));
        pSend->setObjectName("primary");
        pSend->setDefault(true);
        pRow->addWidget(pSend);
        QString name=_strName;
        QString identity;
        QString bio;
        int rank=0;
        auto info=new QLabel(&objChat);
        info->setObjectName("helper");
        info->setWordWrap(true);
        info->hide();
        pBox->insertWidget(pBox->count()-1,info);
        // 刷新资料时也检查好友关系，避免对方解除关系后继续显示可发送状态。
        const auto updatePeer=[&]() {
            auto row=m_objStore.Run("SELECT u.nick,u.login,u.bio,coalesce((SELECT level FROM peer_levels WHERE peer=u.id),"
                "(SELECT min(9999,1+coalesce(sum(typed),0)/1000) FROM typing_runs WHERE uid=u.id)),"
                "EXISTS(SELECT 1 FROM links WHERE min(sender,target)=min(?,u.id) AND max(sender,target)=max(?,u.id) AND accepted=1) "
                "FROM users u WHERE id=?",{c_iMe,c_iMe,_iPeer});
            if (!row.next()) {
                return;
            }
            name=row.value(0).toString();
            const auto login=row.value(1).toString();
            const bool remote=login.startsWith("@lan/");
            const bool linked=row.value(4).toBool();
            rank=row.value(3).toInt();
            bio=remote?(linked?m_objStore.peerBio(_iPeer):QString()):row.value(2).toString();
            identity=remote?"局域网   ·   "+login.mid(5,10):"本机账号   ·   ID "+QString::number(_iPeer+100000);
            QString status=identity;
            QString notice;
            bool writable=linked;
            if (!linked) {
                notice="好友关系已解除，不能继续发送消息。";
            } else if (remote) {
                status=(m_objLan.online(login)?"同网在线   ·   ":"暂未连接   ·   ")+login.mid(5,10);
                if (!m_objLan.active()) {
                    notice="局域网发现已关闭。开启后才能发送和接收消息。";
                    writable=false;
                } else {
                    auto waiting=m_objStore.Run("SELECT count(*) FROM lan_events WHERE owner=? AND peer=? AND status='msg'",{c_iMe,_iPeer});
                    if (waiting.next()&&waiting.value(0).toInt()) {
                        notice=QString("有 %1 条消息等待对方接收，连接后自动重试。").arg(waiting.value(0).toInt());
                    } else if (!m_objLan.online(login)) {
                        notice="对方暂未上线。发送后，消息将在双方同时在线时送达。";
                    }
                }
            }
            banner->setPerson(name,status,rank);
            details->setEnabled(linked);
            pBody->setEnabled(writable);
            pSend->setEnabled(writable&&!pBody->text().trimmed().isEmpty());
            if (info->text()!=notice) {
                info->setText(notice);
                info->setVisible(!notice.isEmpty());
            }
        };
        connect(details,&QPushButton::clicked,&objChat,[&]() {
            updatePeer();
            if (!details->isEnabled()||inspectPeer(&objChat,colors,name,identity,bio,rank,false)!=PeerAction::Remove) {
                return;
            }
            if (m_objLan.Change(_iPeer,"删除")) {
                objChat.accept();
            } else {
                info->setText("未能解除关系，请刷新联系人后再试。");
                info->show();
            }
        });
        qint64 first=0;
        qint64 last=0;
        QHash<qint64,QListWidgetItem*> unconfirmed;
        auto updateDelivery=[&] {
            if (unconfirmed.isEmpty()) {
                return;
            }
            auto rows=m_objStore.Run("SELECT n.seq FROM note_shares n JOIN lan_events e ON "
                "e.owner=n.sender AND e.peer=n.target AND e.token=n.token WHERE n.sender=? AND n.target=? AND e.status='note1'",{c_iMe,_iPeer});
            if (!rows.isActive()) {
                return;
            }
            QSet<qint64> waiting;
            while (rows.next()) {
                waiting.insert(rows.value(0).toLongLong());
            }
            for (auto it=unconfirmed.begin();it!=unconfirmed.end();) {
                if (waiting.contains(it.key())) {
                    ++it;
                } else {
                    auto item=it.value();
                    item->setData(Qt::UserRole+1,item->data(Qt::UserRole+5).toString()+"   ·   已送达");
                    it=unconfirmed.erase(it);
                }
            }
        };
        auto addMessage=[&](const QSqlQuery &row,bool prepend) {
            const bool mine=row.value(1).toLongLong()==c_iMe;
            const auto time=QDateTime::fromMSecsSinceEpoch(row.value(3).toLongLong()).toString("MM-dd HH:mm");
            auto item=new QListWidgetItem(row.value(2).toString());
            const bool shared=!row.value(4).isNull();
            item->setData(Qt::UserRole+4,shared);
            item->setData(Qt::UserRole,mine);
            const auto label=(mine?"我":name)+"    "+time;
            if (shared&&mine&&row.value(5).toString()!="local") {
                item->setData(Qt::UserRole+5,label);
                item->setData(Qt::UserRole+1,label+"   ·   待送达");
                unconfirmed.insert(row.value(0).toLongLong(),item);
            } else {
                item->setData(Qt::UserRole+1,label);
            }
            item->setData(Qt::UserRole+2,row.value(0));
            item->setData(Qt::UserRole+3,mine?m_objStore.m_strNick:name);
            pHistory->insertItem(prepend?0:pHistory->count(),item);
            if (shared) {
                auto card=new NoteCard(mine,item->text(),SharedNoteUi::sizeText(row.value(4).toInt()),colors);
                pHistory->setItemWidget(item,card);
                const auto seq=row.value(0).toLongLong();
                connect(card->view,&QPushButton::clicked,&objChat,[this,&objChat,c_iMe,_iPeer,seq] {
                    if (m_objStore.m_iUser==c_iMe) {
                        SharedNoteUi::view(&objChat,colors,prefs,m_objLan,_iPeer,seq);
                    }
                });
            }
        };
        auto markRead=[&]() {
            m_objStore.Run("INSERT INTO seenchat(reader,peer,lastseq) VALUES(?,?,?) ON CONFLICT(reader,peer) DO UPDATE SET lastseq=excluded.lastseq WHERE lastseq<excluded.lastseq",{c_iMe,_iPeer,last});
        };
        // 首次只取最后一页，向前翻时保持原来的消息在视口内。
        auto readOlder=[&]() {
            auto rows=m_objStore.Run("SELECT c.seq,c.sender,coalesce(n.name,c.body),c.stamp,n.bytes,n.bond FROM chat c LEFT JOIN note_shares n ON n.seq=c.seq WHERE c.seq<? AND ((c.sender=? AND c.target=?) OR (c.sender=? AND c.target=?)) ORDER BY c.seq DESC LIMIT 61",
                {first?first:std::numeric_limits<qint64>::max(),c_iMe,_iPeer,_iPeer,c_iMe});
            auto anchor=pHistory->itemAt(2,1);
            const int offset=anchor?pHistory->visualItemRect(anchor).top():0;
            pHistory->setUpdatesEnabled(false);
            int count=0;
            while (count<60 && rows.next()) {
                first=rows.value(0).toLongLong();
                last=qMax(first,last);
                addMessage(rows,true);
                ++count;
            }
            older->setVisible(count==60 && rows.next());
            updateDelivery();
            rows.finish();
            pHistory->doItemsLayout();
            if (anchor) {
                pHistory->scrollToItem(anchor,QAbstractItemView::PositionAtTop);
                auto bar=pHistory->verticalScrollBar();
                bar->setValue(bar->value()-offset);
            } else if (last) {
                pHistory->scrollToBottom();
                markRead();
            }
            pHistory->setUpdatesEnabled(true);
        };
        connect(older,&QPushButton::clicked,&objChat,readOlder);
        auto jump=new QPushButton("有新消息    ↓",&objChat);
        jump->setAutoDefault(false);
        jump->hide();
        pBox->insertWidget(3,jump);
        const auto fnRead=[&]() {
            // 正向分批追赶，避免一次收到超过一页时跳过中间消息。
            auto rows=m_objStore.Run("SELECT c.seq,c.sender,coalesce(n.name,c.body),c.stamp,n.bytes,n.bond FROM chat c LEFT JOIN note_shares n ON n.seq=c.seq WHERE c.seq>? AND ((c.sender=? AND c.target=?) OR (c.sender=? AND c.target=?)) ORDER BY c.seq LIMIT 100",
                {last,c_iMe,_iPeer,_iPeer,c_iMe});
            auto bar=pHistory->verticalScrollBar();
            // 读历史时只提示有新消息，已经在末尾才自动跟随并标记已读。
            const bool follow=bar->maximum()-bar->value()<28;
            const auto before=last;
            while (rows.next()) {
                last=rows.value(0).toLongLong();
                if (!first) {
                    first=last;
                }
                addMessage(rows,false);
            }
            updateDelivery();
            if (last!=before) {
                if (follow) {
                    jump->hide();
                    pHistory->scrollToBottom();
                    markRead();
                } else {
                    jump->show();
                }
            }
        };
        auto goLatest=[&]() {
            jump->hide();
            pHistory->scrollToBottom();
            markRead();
        };
        connect(jump,&QPushButton::clicked,&objChat,goLatest);
        connect(pHistory->verticalScrollBar(),&QScrollBar::valueChanged,&objChat,[&](int value) {
            if (jump->isVisible()&&value==pHistory->verticalScrollBar()->maximum()) {
                jump->hide();
                markRead();
            }
        });
        connect(pSend,&QPushButton::clicked,&objChat,[&]()
        {
            if (pBody->text().trimmed().isEmpty())
            {
                return;
            }
            if (!m_objLan.Change(_iPeer,"发送",pBody->text()))
            {
                QMessageBox::warning(&objChat,"PineNote","未能发送，请检查好友关系。");
                return;
            }
            pHistory->scrollToBottom();
            growth.synchronize();
            pBody->clear();
            fnRead();
            updatePeer();
            pBody->setFocus();
        });
        QTimer objTimer;
        connect(&objTimer,&QTimer::timeout,&objChat,[&]() {
            updatePeer();
            fnRead();
        });
        objTimer.start(1200);
        updatePeer();
        readOlder();
        pBody->setFocus();
        objChat.showUntilClosed();
        if (objChat.dismissedOutside&&!pBody->text().isEmpty()) {
            chatDrafts.insert(conversation,pBody->text());
        }
        Refresh();
    }

    // 个人资料、好友申请和同网发现共用当前账号的列表。
    void Account()
    {
        const qint64 c_iMe=m_objStore.m_iUser;
        if (c_iMe==0)
        {
            Login();
            return;
        }
        PineDialog objPanel(m_pSide,colors,"好友与账号");
        objPanel.setWindowTitle("PineNote · 本机账号");
        objPanel.setMinimumSize(552,458);
        objPanel.resize(594,632);
        ResizeEdge::install(&objPanel);
        auto *pBox=objPanel.body;
        auto pTitle=new PersonBanner(&objPanel,colors);
        const auto updateName=[&]() {
            pTitle->setPerson(m_objStore.m_strNick,"本机 ID  "+QString::number(c_iMe+100000),Writing::level(growth.xp()));
        };
        updateName();
        auto profile=new QHBoxLayout;
        profile->addWidget(pTitle,1);
        auto edit=new QPushButton("编辑资料",&objPanel);
        edit->setAutoDefault(false);
        profile->addWidget(edit);
        // 资料修改成功后再刷新昵称，取消编辑不改动当前账号。
        connect(edit,&QPushButton::clicked,&objPanel,[&]() {
            PineDialog form(&objPanel,colors,"个人资料");
            form.setFixedWidth(440);
            form.body->addWidget(new QLabel("昵称    ·    1–20 字",&form));
            auto name=new QLineEdit(m_objStore.m_strNick,&form);
            name->setMaxLength(20);
            form.body->addWidget(name);
            form.body->addWidget(new QLabel("个性签名    ·    最多 100 字",&form));
            auto bio=new QLineEdit(&form);
            bio->setMaxLength(100);
            auto row=m_objStore.Run("SELECT bio FROM users WHERE id=?",{c_iMe});
            if (row.next()) {
                bio->setText(row.value(0).toString());
            }
            row.finish();
            form.body->addWidget(bio);
            auto hint=new QLabel("本机用户可搜索查看。开启局域网发现后，签名会同步给已添加的局域网好友。",&form);
            hint->setObjectName("helper");
            hint->setWordWrap(true);
            form.body->addWidget(hint);
            auto save=new QPushButton("保存资料",&form);
            save->setDefault(true);
            save->setObjectName("primary");
            form.body->addWidget(save);
            connect(save,&QPushButton::clicked,&form,[&]() {
                if (!m_objStore.saveProfile(name->text(),bio->text())) {
                    hint->setText("保存失败，请检查昵称是否为空或稍后重试。");
                    return;
                }
                m_objLan.profileChanged();
                updateName();
                Refresh();
                form.accept();
            });
            form.showProfile();
        });
        auto medals=new QPushButton("成就",&objPanel);
        medals->setAutoDefault(false);
        profile->addWidget(medals);
        connect(medals,&QPushButton::clicked,&objPanel,[this]() { growth.showAchievements(); });
        pBox->addLayout(profile);
        auto *pNearby=new QLabel(&objPanel);
        pNearby->setObjectName("presence");
        auto discoverRow=new QHBoxLayout;
        auto discover=new QPushButton(&objPanel);
        discover->setAutoDefault(false);
        discover->setObjectName("discoveryButton");
        discoverRow->addWidget(pNearby,1);
        discoverRow->addWidget(discover);
        pBox->addLayout(discoverRow);
        auto *pSearch=new QLineEdit(&objPanel);
        pSearch->setPlaceholderText("搜索昵称、短码或 PineNote ID");
        pSearch->setClearButtonEnabled(true);
        pBox->addWidget(pSearch);
        auto filters=new QTabBar(&objPanel);
        filters->setObjectName("socialTabs");
        filters->setDrawBase(false);
        filters->addTab("全部");
        filters->addTab("我的好友");
        filters->addTab("好友申请");
        filters->addTab("添加好友");
        pBox->addWidget(filters);
        auto *pList=new QListWidget(&objPanel);
        pList->setMouseTracking(true);
        pList->setUniformItemSizes(true);
        pList->setItemDelegate(new PeopleDelegate(pList,colors));
        pList->setObjectName("peopleList");
        pList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        pList->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        auto empty=new QLabel(&objPanel);
        empty->setAlignment(Qt::AlignCenter);
        empty->setObjectName("emptyPeople");
        pBox->addWidget(empty,1);
        pBox->addWidget(pList,1);
        auto *pNote=new QLabel("添加同网成员前，请核对对方的身份短码。",&objPanel);
        pNote->setObjectName("helper");
        pNote->setWordWrap(true);
        pBox->addWidget(pNote);
        auto *pLogout=new QPushButton("退出登录",&objPanel);
        pLogout->setAutoDefault(false);
        profile->addWidget(pLogout);
        // 已开启时复制身份短码，首次开启若无法保存偏好则撤回发现状态。
        connect(discover,&QPushButton::clicked,&objPanel,[&](){
            if (m_objLan.active()) {
                QApplication::clipboard()->setText(QString::fromLatin1(m_objLan.m_bufPublic.toHex().left(10)));
                pNote->setText("已复制身份短码。请让对方在同一网络搜索这个短码。");
                return;
            }
            if (!m_objLan.Start()) {
                m_objLan.Stop();
                pNote->setText("未连接到可用的局域网，请检查网络或专用网络防火墙。");
                return;
            }
            const bool wasEnabled=prefs.m_bPresence;
            prefs.m_bPresence=true;
            if (!prefs.Save()) {
                prefs.m_bPresence=wasEnabled;
                m_objLan.Stop();
                pNote->setText("启动失败，无法保存自动发现设置。");
                return;
            }
            pNote->setText("已开启自动发现，可在「好友与账号」设置中关闭。");
            filters->setCurrentIndex(3);
            if (m_objLan.m_fnList) {
                m_objLan.m_fnList();
            }
        });
        // 刷新后恢复滚动位置，避免附近成员变化时打断浏览。
        const auto fnQuery=[&]()
        {
            const int scroll=pList->verticalScrollBar()->value();
            pList->setUpdatesEnabled(false);
            pList->clear();
            const QString c_strTerm=pSearch->text().trimmed();
            const int c_nCount=m_objLan.List(pList,c_strTerm);
            pNearby->setText(c_nCount<0?"开启后，同网成员可见昵称与身份短码":
                QString("同网在线  %1 人     ·     我的短码  %2").arg(c_nCount).arg(QString::fromLatin1(m_objLan.m_bufPublic.toHex().left(10))));
            discover->setText(c_nCount<0?"开启自动发现":"复制短码");
            auto objRows=m_objStore.Run("SELECT u.id,u.nick,l.accepted,l.sender,u.login,coalesce((SELECT level FROM peer_levels WHERE peer=u.id),(SELECT min(9999,1+coalesce(sum(typed),0)/1000) FROM typing_runs WHERE uid=u.id)),CASE WHEN u.login LIKE '@lan/%' THEN CASE WHEN l.accepted=1 THEN p.bio END ELSE u.bio END "
                "FROM users u LEFT JOIN peer_profiles p ON p.owner=? AND p.peer=u.id LEFT JOIN links l ON (l.sender=? AND l.target=u.id) OR (l.target=? AND l.sender=u.id) WHERE u.id<>? AND (u.login NOT LIKE '@lan/%' OR l.sender IS NOT NULL) AND ((?='' AND l.sender IS NOT NULL) OR (?<>'' AND (instr(lower(u.nick),lower(?)) OR (u.login LIKE '@lan/%' AND instr(substr(u.login,6,10),lower(?))) OR CAST(u.id+100000 AS TEXT)=?))) ORDER BY l.accepted,u.id DESC LIMIT 200",{c_iMe,c_iMe,c_iMe,c_iMe,c_strTerm,c_strTerm,c_strTerm,c_strTerm,c_strTerm});
            while (objRows.next())
            {
                const qint64 c_iId=objRows.value(0).toLongLong();
                const QString c_strName=objRows.value(1).toString();
                const QString c_strMode=objRows.value(2).isNull()?"申请":objRows.value(2).toBool()?"聊天":objRows.value(3).toLongLong()==c_iMe?"已申请":"收到申请";
                const QString c_strLogin=objRows.value(4).toString();
                const QString c_strIdentity=c_strLogin.startsWith("@lan/")?
                    (m_objLan.online(c_strLogin)?"同网在线   ·   ":"暂未连接   ·   ")+c_strLogin.mid(5,10):"本机 ID  "+QString::number(c_iId+100000);
                auto *pItem=new QListWidgetItem(c_strName+"    "+c_strIdentity+"    "+c_strMode,pList);
                const auto bio=objRows.value(6).toString();
                const auto detail=bio.isEmpty()?c_strIdentity:c_strIdentity+"   ·   "+bio;
                pItem->setData(Qt::UserRole+4,detail);
                pItem->setToolTip((c_strName+"  "+detail).toHtmlEscaped());
                if (c_strMode=="聊天") {
                    pItem->setData(Qt::UserRole+5,objRows.value(5));
                }
                pItem->setData(Qt::UserRole,c_iId);
                pItem->setData(Qt::UserRole+1,c_strMode);
                pItem->setData(Qt::UserRole+2,c_strName);
            }
            int count=0;
            int incoming=0;
            const int filter=filters->currentIndex();
            for (int i=0;i<pList->count();++i) {
                auto item=pList->item(i);
                const QString action=item->data(Qt::UserRole+1).toString();
                const bool visible=filter==0 || (filter==1&&action=="聊天") ||
                    (filter==2&&(action=="收到申请"||action=="已申请")) || (filter==3&&action=="申请");
                item->setHidden(!visible);
                count+=visible;
                incoming+=action=="收到申请";
            }
            filters->setTabText(2,incoming?QString("好友申请  %1").arg(incoming):QString("好友申请"));
            const auto hint=c_nCount<0?"点击上方「开启自动发现」，无需配置 IP":"正在查找同一网络的成员，请让对方也开启自动发现";
            empty->setText(!c_strTerm.isEmpty()?"没有符合条件的成员，试试完整的本机 ID 或短码":
                filter==1?"还没有好友，去「添加好友」看看":filter==2?"暂无好友申请":
                QString(hint)+"\n\n也可以直接搜索本机账号的昵称或 ID");
            empty->setVisible(!count);
            pList->setVisible(count>0);
            pList->verticalScrollBar()->setValue(scroll);
            pList->setUpdatesEnabled(true);
        };
        QTimer searchDelay;
        searchDelay.setSingleShot(true);
        connect(&searchDelay,&QTimer::timeout,&objPanel,fnQuery);
        connect(pSearch,&QLineEdit::textChanged,&objPanel,[&](){ searchDelay.start(130); });
        connect(filters,&QTabBar::currentChanged,&objPanel,fnQuery);
        connect(pList,&QListWidget::itemClicked,&objPanel,[pList](QListWidgetItem *item){
            const auto area=pList->visualItemRect(item).adjusted(2,2,-2,-2);
            const QRect action(area.right()-94,area.center().y()-15,84,31);
            if (action.contains(pList->viewport()->mapFromGlobal(QCursor::pos()))) {
                emit pList->itemActivated(item);
            }
        });
        connect(pList,&QListWidget::itemActivated,&objPanel,[&](QListWidgetItem *_pItem) {
            if (!_pItem) {
                return;
            }
            // 模态窗口打开时局域网刷新可能重建列表，先取出所需的值。
            const auto identity=_pItem->data(Qt::UserRole+4).toString();
            const auto c_bufPeer=_pItem->data(Qt::UserRole+3).toByteArray();
            if (!c_bufPeer.isEmpty())
            {
                pNote->setText(m_objLan.Invite(c_bufPeer)?"已发送好友申请":"未能申请，请检查对方是否在线");
                searchDelay.start(0);
                return;
            }
            const qint64 c_iId=_pItem->data(Qt::UserRole).toLongLong();
            QString strMode=_pItem->data(Qt::UserRole+1).toString();
            const QString c_strName=_pItem->data(Qt::UserRole+2).toString();
            if (strMode=="聊天")
            {
                objPanel.accept();
                Chat(c_iId,c_strName);
                return;
            }
            if (strMode=="已申请")
            {
                return;
            }
            if (strMode=="收到申请")
            {
                const auto answer=inspectPeer(&objPanel,colors,c_strName,identity,{},0,true);
                if (answer==PeerAction::None) {
                    return;
                }
                strMode=answer==PeerAction::Accept?"同意":"拒绝";
            }
            const bool ok=m_objLan.Change(c_iId,strMode);
            pNote->setText(!ok?"关系已变化，请刷新后重试":strMode=="申请"?"好友申请已发送":strMode=="同意"?"已成为好友，现在可以发消息了。":"已拒绝这条好友申请");
            searchDelay.start(0);
            Refresh();
        });
        connect(pLogout,&QPushButton::clicked,&objPanel,[&]()
        {
            if (!ticket.forget()||!growth.logout()) {
                pNote->setText("未能完成退出，请检查账号库并重试。");
                return;
            }
            m_objLan.Stop();
            chatDrafts.clear();
            m_objStore.m_iUser=0;
            m_objStore.m_strNick.clear();
            objPanel.accept();
        });
        fnQuery();
        m_objLan.m_fnList=[&]() {
            if (objPanel.isVisible()&&!searchDelay.isActive()) {
                searchDelay.start(60);
            }
        };
        objPanel.showUntilClosed();
        m_objLan.m_fnList={};
        Refresh();
    }

    void filterFriends() {
        const auto term=m_pSide->friendSearch->text().trimmed();
        auto list=m_pSide->m_lstContacts[0];
        for (int i=0;i<list->count();++i) {
            auto item=list->item(i);
            item->setHidden(!item->text().contains(term,Qt::CaseInsensitive));
        }
    }

    void Refresh()
    {
        const auto c_iMe=m_objStore.m_iUser;
        growth.synchronize();
        // 一次查询结束后统一更新红点。
        const auto compactName=[&](QPushButton *button) {
            button->setToolTip(m_objStore.m_strNick.toHtmlEscaped());
            return button->fontMetrics().elidedText(m_objStore.m_strNick,Qt::ElideRight,114).replace("&","&&");
        };
        const auto top=compactName(m_pTop);
        const auto bottom=compactName(m_pBottom);
        m_pSide->friendSearch->setVisible(c_iMe!=0);
        if (!c_iMe) {
            m_pSide->friendSearch->clear();
        }
        m_pTop->setText(c_iMe?top:QString("登录"));
        m_pBottom->setText(c_iMe?"●  "+bottom:QString("登录 / 注册"));
        if (!c_iMe) {
            m_objPoll.stop();
            m_pSide->updateIndicators(false,false);
            for (int n=0;n<2;++n) {
                m_pSide->m_lstContacts[n]->clear();
                m_pSide->m_lstOpen[n]->setText("登录 / 注册");
                m_pSide->m_lstTitles[n]->setText(n?"好友消息   0":"好友列表   0");
            }
            return;
        }
        // 按会话索引分别定位双方最新消息，不再合并扫描每一条历史记录。
        auto rows=m_objStore.Run(R"SQL(
            WITH friends AS (
                SELECT u.id,u.nick,CASE WHEN u.login LIKE '@lan/%' THEN
                  (SELECT bio FROM peer_profiles WHERE owner=? AND peer=u.id) ELSE u.bio END signature,
                  coalesce((SELECT max(seq) FROM chat WHERE sender=? AND target=u.id),0) sent,
                  coalesce((SELECT max(seq) FROM chat WHERE sender=u.id AND target=?),0) received,
                  coalesce(s.lastseq,0) seen,
                  coalesce((SELECT level FROM peer_levels WHERE peer=u.id),
                           (SELECT min(9999,1+coalesce(sum(typed),0)/1000) FROM typing_runs WHERE uid=u.id)) lvl
                FROM users u JOIN links l ON (l.sender=? AND l.target=u.id) OR (l.target=? AND l.sender=u.id)
                LEFT JOIN seenchat s ON s.reader=? AND s.peer=u.id WHERE l.accepted=1
            )
            SELECT id,nick,max(sent,received) latest,
                CASE WHEN received>seen THEN (SELECT count(*) FROM
                  (SELECT 1 FROM chat WHERE sender=friends.id AND target=? AND seq>friends.seen LIMIT 100)) ELSE 0 END,
                lvl,coalesce(n.name,substr(c.body,1,80)),n.seq IS NOT NULL,signature
            FROM friends LEFT JOIN chat c ON c.seq=max(sent,received) LEFT JOIN note_shares n ON n.seq=c.seq ORDER BY latest DESC,id
        )SQL",{c_iMe,c_iMe,c_iMe,c_iMe,c_iMe,c_iMe,c_iMe});
        if (!rows.isActive()) {
            return;
        }
        const auto selected=m_pSide->m_lstContacts[0]->currentItem();
        const auto selectedId=selected?selected->data(Qt::UserRole):QVariant();
        int counts[2]={};
        bool unread=false;
        while (rows.next()) {
            unread=unread||rows.value(3).toBool();
            for (int n=0;n<(rows.value(2).toLongLong()?2:1);++n) {
                auto list=m_pSide->m_lstContacts[n];
                auto item=list->item(counts[n]++);
                if (!item) {
                    item=new QListWidgetItem(list);
                }
                item->setText(rows.value(1).toString());
                item->setData(Qt::UserRole,rows.value(0));
                item->setData(Qt::UserRole+1,rows.value(1));
                item->setData(Qt::UserRole+2,rows.value(4));
                item->setData(Qt::UserRole+3,n&&prefs.m_bAlerts?rows.value(3).toInt():0);
                const auto detail=rows.value(n?5:7).toString().simplified();
                item->setData(Qt::UserRole+4,detail);
                item->setToolTip(detail.toHtmlEscaped());
                if (!n&&rows.value(0)==selectedId) {
                    list->setCurrentItem(item);
                }
                item->setData(Qt::UserRole+5,n&&rows.value(6).toBool());
            }
        }
        for (int n=0;n<2;++n) {
            auto list=m_pSide->m_lstContacts[n];
            while (list->count()>counts[n]) {
                delete list->takeItem(list->count()-1);
            }
            m_pSide->m_lstTitles[n]->setText(QString(n?"好友消息   %1":"好友列表   %1").arg(counts[n]));
            m_pSide->m_lstOpen[n]->setText(n?"发起聊天":"局域网 / 加好友");
        }
        m_pSide->m_lstContacts[0]->sortItems();
        filterFriends();
        auto objPending=m_objStore.Run("SELECT count(*) FROM links WHERE target=? AND accepted=0",{c_iMe});
        const bool pending=objPending.next()&&objPending.value(0).toInt()>0;
        m_pSide->updateIndicators(prefs.m_bAlerts&&pending,prefs.m_bAlerts&&unread);
        if (pending)
        {
            m_pSide->m_lstOpen[0]->setText("好友申请 ("+objPending.value(0).toString()+") / 局域网");
        }
        m_objPoll.start(1800);
    }
public:
    bool sendNote(const QString &name,const QByteArray &data,const QString &root={}) {
        if (!NoteShares::validName(name)||data.isEmpty()||data.size()>NoteBundle::textLimit) {
            QMessageBox::information(m_pSide,"发送给好友",data.isEmpty()?"当前笔记为空，请先输入内容。":
                data.size()>NoteBundle::textLimit?"只读笔记暂时支持 2 MiB 以内的正文。":"请先修改文件名再发送。");
            return false;
        }
        if (!m_objStore.m_iUser) {
            Login();
        }
        if (!m_objStore.m_iUser||!SharedNoteUi::choose(m_pSide,colors,m_objStore,m_objLan,name,data,root)) {
            return false;
        }
        Refresh();
        return true;
    }

    // 恢复本机身份后按保存的偏好启动局域网发现。
    void restoreLogin() {
        if (!m_objStore.m_iUser&&prefs.m_bRemember&&ticket.restore()) {
            growth.login();
            if (prefs.m_bPresence) {
                m_objLan.Start();
            }
            Refresh();
        }
    }
    void settingsChanged(const Preferences &old) {
        if (m_objStore.m_iUser<=0) {
            return;
        }
        if (prefs.m_bRemember!=old.m_bRemember && !(prefs.m_bRemember?ticket.remember():ticket.forget())) {
            QMessageBox::warning(m_pSide,"PineNote","自动登录票据未更新，请稍后再试。");
        }
        if (prefs.m_bPresence!=old.m_bPresence) {
            if (prefs.m_bPresence) {
                if (!m_objLan.Start()) {
                    QMessageBox::warning(m_pSide,"PineNote","无法开启自动发现，请检查网卡状态。");
                }
            } else {
                m_objLan.Stop();
            }
        }
        Refresh();
    }
    void credit(int count) {
        growth.credit(count);
    }
    bool flush() {
        return growth.flush();
    }
#ifdef PINE_CHECK
    // 界面验收使用隔离的演示账号和会话，覆盖长列表翻页。
    bool captureExamples() {
        if (!m_objStore.Open()||!qEnvironmentVariableIsSet("PINE_QT_DATA")) {
            return false;
        }
        bool saved=true;
        auto capture=[&](const QString &name) {
            QTimer::singleShot(35,this,[&,name](){
                auto dlg=qobject_cast<QDialog*>(QApplication::activeModalWidget());
                if (!dlg) {
                    for (auto widget:QApplication::topLevelWidgets()) {
                        if (auto panel=dynamic_cast<PineDialog*>(widget); panel && panel->isVisible()) {
                            dlg=panel;
                            break;
                        }
                    }
                }
                if (dlg) {
                    if (name=="friends"||name=="peerCard") {
                        const auto label=name=="friends"?"编辑资料":"好友资料";
                        bool opened=false;
                        for (auto button:dlg->findChildren<QPushButton*>()) {
                            if (button->text()!=label||!button->isEnabled()) {
                                continue;
                            }
                            QTimer::singleShot(20,dlg,[&] {
                                for (auto child:dlg->findChildren<QDialog*>()) {
                                    if (child->isVisible()) {
                                        opened=child->height()>=150&&child->width()>=400&&dlg->isVisible();
                                        child->reject();
                                    }
                                }
                            });
                            button->click();
                            break;
                        }
                        saved=saved&&opened;
                    }
                    if (name=="draft"||name=="resume") {
                        auto input=dlg->findChild<QLineEdit*>("messageInput");
                        if (!input||QApplication::activeModalWidget()) {
                            saved=false;
                        } else if (name=="draft") {
                            input->setText("未发送的草稿");
                            const QPoint pos(2,2);
                            QMouseEvent click(QEvent::MouseButtonPress,pos,m_pSide->mapToGlobal(pos),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
                            QApplication::sendEvent(m_pSide,&click);
                            saved=saved&&!dlg->isVisible();
                        } else {
                            saved=saved&&input->text()=="未发送的草稿";
                        }
                    } else if (name=="pages") {
                        auto list=dlg->findChild<QListWidget*>("conversation");
                        auto check=[&](int total,int start) {
                            if (!list||list->count()!=total) {
                                return false;
                            }
                            for (int i=0;i<total;++i) {
                                if (list->item(i)->text().toInt()!=start+i) {
                                    return false;
                                }
                            }
                            return true;
                        };
                        saved=saved&&check(60,66);
                        for (auto button:dlg->findChildren<QPushButton*>()) {
                            if (button->text()=="查看更早的消息") {
                                button->click();
                                saved=saved&&check(120,6);
                                button->click();
                                saved=saved&&check(125,1)&&button->isHidden();
                            }
                        }
                        saved=saved&&check(125,1);
                    } else {
                        saved=dlg->grab().save("review-"+name+".png") && saved;
                    }
                    dlg->reject();
                } else {
                    saved=false;
                    QApplication::closeAllWindows();
                }
            });
        };
        capture("login");
        Login();
        m_objStore.m_iUser=1;
        m_objStore.m_strNick="北辰";
        m_objStore.Run("DELETE FROM typing_runs WHERE uid=1",{});
        m_objStore.Run("INSERT INTO typing_runs VALUES(1,'sample',12345)",{});
        m_objStore.Run("INSERT INTO typing_runs VALUES(2,'sample',56000)",{});
        growth.login();
        m_objStore.Run("UPDATE users SET nick='青禾' WHERE id=2",{});
        m_objStore.Run("INSERT INTO users(id,login,nick,salt,hash) VALUES (3,'example3','晚风',X'',X''),(4,'example4','云舟',X'',X''),(5,'example5','松间',X'',X'')",{});
        m_objStore.Run("INSERT INTO links VALUES (1,3,1),(4,1,0),(1,5,0)",{});
        m_objStore.Run("DELETE FROM chat",{});
        m_objStore.Run("INSERT INTO chat(sender,target,body,stamp) VALUES(2,1,'周末的读书会，你准备分享哪一章？',1782522000000),(1,2,'我想聊聊第三章，整理了几段摘录。',1782522060000),(2,1,'好呀，可以把笔记发给我吗？',1782522120000),(1,2,'当然，我再补两张插图，晚上发给你。',1782522180000)",{});
        growth.credit(55);
        if (!growth.flush()||growth.xp()!=12400||!growth.flush()||!growth.logout()) {
            return false;
        }
        growth.login();
        if (growth.xp()!=12400) {
            return false;
        }
        Refresh();
        m_objStore.Run("UPDATE users SET bio='松间读书' WHERE id=2",{});
        Refresh();
        auto chatList=m_pSide->m_lstContacts[1];
        auto contacts=m_pSide->m_lstContacts[0];
        auto matches=contacts->findItems("青禾",Qt::MatchExactly);
        if (matches.size()!=1||matches.first()->data(Qt::UserRole+4).toString()!="松间读书"||
            !chatList->count()||chatList->item(0)->data(Qt::UserRole+4).toString()=="松间读书") {
            return false;
        }
        m_pSide->friendSearch->setText("晚风");
        saved=saved&&matches.first()->isHidden();
        m_pSide->friendSearch->clear();
        saved=saved&&!matches.first()->isHidden();
        m_pSide->Navigate(3);
        QApplication::processEvents();
        if (!chatList->isVisible()||!chatList->count()||!m_pSide->window()->grab().save("review-studio.png")) {
            return false;
        }
        m_pSide->Navigate(0);
        QApplication::processEvents();
        capture("achievements");
        growth.showAchievements();
        capture("friends");
        Account();
        capture("request");
        inspectPeer(m_pSide,colors,"云舟","本机 ID  100004",{},0,true);
        capture("profile");
        inspectPeer(m_pSide,colors,"青禾","本机账号   ·   ID 100002","这周在读一本关于森林的书。",57,false);
        capture("peerCard");
        Chat(2,"青禾");
        capture("draft");
        Chat(2,"青禾");
        capture("resume");
        Chat(2,"青禾");
        capture("chat");
        Chat(2,"青禾");
        m_objStore.Run("WITH RECURSIVE n(i) AS (VALUES(1) UNION ALL SELECT i+1 FROM n WHERE i<125) INSERT INTO chat(sender,target,body,stamp) SELECT 3,1,i,1782522180000 FROM n",{});
        capture("pages");
        Chat(3,"晚风");
        auto recent=m_pSide->m_lstContacts[1];
        if (recent->count()!=2||recent->item(0)->data(Qt::UserRole+4).toString()!="125"||
            recent->item(0)->data(Qt::UserRole+3).toBool()) {
            return false;
        }
        QTemporaryDir pictures;
        QImage image(900,380,QImage::Format_RGB32);
        image.fill(colors.m_clrShade);
        {
            QPainter canvas(&image);
            canvas.setPen(colors.m_clrAccent);
            auto face=canvas.font();
            face.setPointSize(25);
            canvas.setFont(face);
            canvas.drawText(image.rect(),Qt::AlignCenter,"PineNote   ·   图片预览");
        }
        if (!pictures.isValid()||!image.save(pictures.filePath("test.png"))) {
            return false;
        }
        const auto sample=QString("# 只读测试\n\n- [ ] 不可修改\n\n![本地图片](test.png)");
        QTimer::singleShot(40,this,[&] {
            for (auto widget:QApplication::topLevelWidgets()) {
                if (widget->objectName()!="shareDialog"||!widget->isVisible()) {
                    continue;
                }
                auto list=widget->findChild<QListWidget*>("shareFriends");
                auto button=widget->findChild<QPushButton*>("primary");
                auto modes=widget->findChildren<QRadioButton*>();
                if (list&&button&&modes.size()==3&&modes.first()->isChecked()&&!modes[1]->isEnabled()&&!modes.last()->isEnabled()&&!button->isEnabled()) {
                    for (int i=0;i<list->count();++i) {
                        if (list->item(i)->data(Qt::UserRole).toLongLong()==2) {
                            list->setCurrentRow(i);
                            auto images=widget->findChild<QCheckBox*>("includePictures");
                            auto strip=widget->findChild<QListWidget*>("shareThumbnails");
                            if (!images||!strip||images->isChecked()||!images->isVisible()) {
                                saved=false;
                                break;
                            }
                            images->click();
                            QElapsedTimer wait;
                            wait.start();
                            while (!button->isEnabled()&&wait.elapsed()<3000) {
                                QCoreApplication::processEvents(QEventLoop::AllEvents,20);
                            }
                            saved=strip->count()==1&&widget->grab().save("review-share.png")&&saved;
                            button->click();
                            break;
                        }
                    }
                }
                if (widget->isVisible()) {
                    widget->close();
                }
                break;
            }
        });
        if (!sendNote("C++编码规范.md",sample.toUtf8(),pictures.path())) {
            return false;
        }
        auto sent=m_objStore.Run("SELECT seq FROM note_shares WHERE sender=1 AND target=2",{});
        if (!sent.next()) {
            return false;
        }
        const auto sharedSeq=sent.value(0).toLongLong();
        sent.finish();
        if (!growth.logout()) {
            return false;
        }
        m_objStore.m_iUser=2;
        growth.login();
        bool checkedReader=false;
        QTimer::singleShot(40,this,[&] {
            for (auto widget:QApplication::topLevelWidgets()) {
                auto chat=dynamic_cast<PineDialog*>(widget);
                if (!chat||!chat->isVisible()) {
                    continue;
                }
                auto list=chat->findChild<QListWidget*>("conversation");
                auto last=list&&list->count()?list->item(list->count()-1):nullptr;
                if (last&&last->data(Qt::UserRole+2).toLongLong()==sharedSeq&&last->data(Qt::UserRole+4).toBool()) {
                    QTimer::singleShot(40,chat,[&] {
                        for (auto win:QApplication::topLevelWidgets()) {
                            auto panel=dynamic_cast<PineDialog*>(win);
                            if (!panel||panel->objectName()!="noteViewer"||!panel->isVisible()) {
                                continue;
                            }
                            if (auto open=panel->findChild<QPushButton*>("primary")) {
                                open->click();
                                if (auto reader=dynamic_cast<Paper*>(panel->findChild<QTextEdit*>("sharedReader"))) {
                                    QKeyEvent key(QEvent::KeyPress,Qt::Key_A,Qt::NoModifier,"a");
                                    QApplication::sendEvent(reader,&key);
                                    auto embedded=reader->m_pSyntax->Preview("test.png");
                                    saved=panel->grab().save("review-shared-image.png")&&saved;
                                    const auto frame=reader->viewport()->grab().toImage();
                                    int painted=0;
                                    for (int y=0;y<frame.height();y+=8) {
                                        for (int x=0;x<frame.width();x+=8) {
                                            if (frame.pixelColor(x,y)==colors.m_clrShade) {
                                                ++painted;
                                            }
                                        }
                                    }
                                    const bool loaded=reader->isVisible()&&painted>300&&reader->m_pSyntax->hasPictures&&embedded&&embedded->size()==image.size()&&
                                        !reader->m_pSyntax->Preview("other.png");
                                    checkedReader=loaded&&reader->isReadOnly()&&!reader->m_pSyntax->allowLocalImages&&reader->toPlainText()==sample&&
                                        reader->textInteractionFlags()==Qt::NoTextInteraction&&reader->contextMenuPolicy()==Qt::NoContextMenu;
                                }
                            }
                            panel->reject();
                            break;
                        }
                    });
                    auto card=dynamic_cast<NoteCard*>(list->itemWidget(last));
                    if (card&&card->isVisible()&&last->text()=="C++编码规范.md") {
                        saved=chat->grab().save("review-note-card.png")&&saved;
                        card->view->click();
                    }
                }
                chat->reject();
                break;
            }
        });
        Chat(1,"北辰");
        if (!checkedReader) {
            return false;
        }
        if (growth.xp()!=56000||!growth.logout()) {
            return false;
        }
        m_objStore.m_iUser=0;
        m_objStore.m_strNick.clear();
        Refresh();
        return saved;
    }
#endif
    SocialPanel(Sidebar *_pSide,QPushButton *_pTop,QPushButton *_pBottom,Theme &theme,QMainWindow *window,Preferences &options):QObject(_pSide),colors(theme),prefs(options),growth(m_objStore,theme,window),m_pSide(_pSide),m_pTop(_pTop),m_pBottom(_pBottom)
    {
        if (!_pSide||!_pTop||!_pBottom||_pSide->m_lstContacts.size()!=2)
        {
            return;
        }
        for (int n=0;n<2;++n) {
            auto list=m_pSide->m_lstContacts[n];
            list->setUniformItemSizes(true);
            list->setMouseTracking(true);
            list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
            list->setItemDelegate(new ContactDelegate(list,colors,n==1));
        }
        connect(_pTop,&QPushButton::clicked,this,&SocialPanel::Account);
        connect(_pBottom,&QPushButton::clicked,this,&SocialPanel::Account);
        connect(_pSide->friendSearch,&QLineEdit::textChanged,this,&SocialPanel::filterFriends);
        connect(_pSide->m_lstOpen[0],&QPushButton::clicked,this,&SocialPanel::Account);
        connect(_pSide->m_lstOpen[1],&QPushButton::clicked,this,[this] {
            if (!m_objStore.m_iUser) {
                Account();
                return;
            }
            m_pSide->Navigate(2);
            m_pSide->friendSearch->setFocus();
            m_pSide->friendSearch->selectAll();
        });
        for (auto *pList:_pSide->m_lstContacts)
        {
            connect(pList,&QListWidget::itemActivated,this,[this](QListWidgetItem *_pItem)
            {
                if (_pItem)
                {
                    Chat(_pItem->data(Qt::UserRole).toLongLong(),_pItem->data(Qt::UserRole+1).toString());
                }
            });
        }
        // 合并短时间内到达的多条消息，避免反复重建同一份侧栏。
        auto inbox=new QTimer(this);
        inbox->setSingleShot(true);
        connect(inbox,&QTimer::timeout,this,&SocialPanel::Refresh);
        m_objLan.m_fnChange=[inbox]() {
            if (!inbox->isActive()) {
                inbox->start(60);
            }
        };
        // 用数据库版本号检测其他本机窗口提交的变化。
        connect(&m_objPoll,&QTimer::timeout,this,[this]()
        {
            auto objVersion=m_objStore.Run("PRAGMA data_version",{});
            if (objVersion.next()&&m_iVersion!=objVersion.value(0).toLongLong())
            {
                m_iVersion=objVersion.value(0).toLongLong();
                Refresh();
                if (m_objLan.m_fnList) {
                    m_objLan.m_fnList();
                }
            }
        });
    }
};
#endif // _PINENOTE_SOCIALPANEL_H_
