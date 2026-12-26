/**
 * Copyright (c) 2026 zaxen
 * @file SocialPanel.h
 * @brief 本机身份、好友管理与聊天界面
 * @author zaxen
 * @date 2026-12-26
 * @version 开发中
 * @note 本机身份、好友管理与聊天界面
 */
#ifndef _PINENOTE_SOCIALPANEL_H_ // 防止重复包含
#define _PINENOTE_SOCIALPANEL_H_ ///< 头文件保护
#include "Growth.h"
#include "PeerDialogs.h"
#include "LoginTicket.h"
#include "Preferences.h"
#include "Nearby.h" // 局域网与本机账号
#include "Sidebar.h" // 引入"Sidebar.h"接口

class SocialPanel : public QObject ///< 当前窗口的本机会话
{ // 开始处理
    const Theme &colors;
    LocalUsers m_objStore; ///< 本地存储
    Preferences &prefs;
    LoginTicket ticket{m_objStore};
    Writing::Growth growth;
    Nearby m_objLan{m_objStore}; ///< 每次登录绑定一个发现身份
    Sidebar *m_pSide; ///< 侧栏
    QPushButton *m_pTop; ///< 顶部入口
    QPushButton *m_pBottom; ///< 状态入口
    QTimer m_objPoll; ///< 跨窗口变更检查
    qint64 m_iVersion=-1; ///< 上次数据库版本

    /**
     * @brief 显示本机登录和注册窗口
     * @return 无
     * @note 显示本机登录和注册窗口
     */
    void Login()
    { // 开始处理
        PineDialog objDialog(m_pSide,colors,"PineNote   /   账号"); ///< 模态窗口
        objDialog.setWindowTitle("PineNote · 本机账号"); ///< 明确隔离环境
        objDialog.setFixedWidth(480); ///< 适配中文提示
        auto *pBox=objDialog.body; ///< 表单
        pBox->setContentsMargins(28,12,28,26); ///< 对齐原版留白
        pBox->setSpacing(12); ///< 输入间距
        auto *pTabs=new QTabBar(&objDialog); ///< 登录注册切换
        pTabs->setDrawBase(false);
        pTabs->setExpanding(true);
        pTabs->setObjectName("socialTabs");
        pTabs->addTab("登录"); ///< 默认状态
        pTabs->addTab("注册"); ///< 注册入口
        pTabs->addTab("原版账号"); ///< 只读验证旧账号
        pBox->addWidget(pTabs); ///< 顶部标签
        auto *pLogin=new QLineEdit(&objDialog); ///< 登录名
        pLogin->setPlaceholderText("账号   3–32 位，字母开头"); ///< 账号规则
        auto *pPassword=new QLineEdit(&objDialog); ///< 密码
        pPassword->setEchoMode(QLineEdit::Password); ///< 隐藏内容
        pPassword->setPlaceholderText("密码   8–128 位"); ///< 密码规则
        auto *pNick=new QLineEdit(&objDialog); ///< 昵称
        pNick->setPlaceholderText("昵称   1–20 字"); ///< 昵称要求
        pNick->hide(); ///< 仅注册需要
        pBox->addWidget(new QLabel("账号",&objDialog));
        pBox->addWidget(pLogin); ///< 登录名输入
        pBox->addWidget(new QLabel("密码",&objDialog));
        pBox->addWidget(pPassword); ///< 密码输入
        pBox->addWidget(pNick); ///< 昵称输入
        auto *pDiscover=new QCheckBox("局域网自动发现（同网设备可见昵称和短码）",&objDialog); ///< 登录前说明可见范围
        auto remember=new QCheckBox("自动登录 30 天",&objDialog);
        remember->setChecked(prefs.m_bRemember);
        pBox->addWidget(remember);
        pDiscover->setChecked(prefs.m_bPresence); ///< 免配置发现
        pBox->addWidget(pDiscover); ///< 允许关闭
        auto *pNote=new QLabel("已有旧版账号请选「原版账号」，在原电脑登录。",&objDialog); ///< 数据范围
        pNote->setObjectName("helper");
        pNote->setWordWrap(true); ///< 长消息换行
        pBox->addWidget(pNote); ///< 错误反馈
        auto *pGo=new QPushButton("登录 PineNote",&objDialog); ///< 提交
        pGo->setObjectName("primary"); ///< 主按钮
        pGo->setDefault(true); ///< 回车提交
        pBox->addWidget(pGo); ///< 底部按钮
        connect(pTabs,&QTabBar::currentChanged,&objDialog,[pGo,pNick,pNote](int _nIndex) ///< 模式切换
        { // 开始处理
            pNote->setText(_nIndex==2?"在原电脑上验证旧账号，不修改旧版数据。":_nIndex==1?"新账号会保存在当前电脑上。":"登录本机账号，或选择「原版账号」沿用旧版身份。");
            pNick->setVisible(_nIndex==1); ///< 注册显示昵称
            pGo->setText(_nIndex==1?"注册并登录":"登录 PineNote"); ///< 提示动作
        }); // 结束当前作用域
        using Result=std::tuple<qint64,QString,QString>; ///< 只传递身份与提示
        QFutureWatcher<Result> objWatch; ///< 不在界面线程计算密码
        connect(pGo,&QPushButton::clicked,&objDialog,[&]() ///< 提交一次
        { // 开始处理
            objDialog.setEnabled(false); ///< 防止重复提交
            pNote->setText("正在验证本机账号…"); ///< 提示等待
            const bool c_bNew=pTabs->currentIndex()==1; ///< 当前模式
            const bool c_bOld=pTabs->currentIndex()==2; ///< 原版凭证
            objWatch.setFuture(QtConcurrent::run([strLogin=pLogin->text(),strPassword=pPassword->text(),strNick=pNick->text(),c_bNew,c_bOld]() ///< 数据按值进入后台
            { // 开始处理
                LocalUsers objWorker; ///< 线程专用连接
                if (c_bOld) ///< 原版登录
                { // 开始处理
                    const auto c_strDir=qEnvironmentVariable("PINE_DATA",QDir(qEnvironmentVariable("LOCALAPPDATA")).filePath("PineNote/accounts")); ///< 与原版一致
                    objWorker.Legacy(strLogin,strPassword,QDir(c_strDir).filePath("pine.db")); ///< 原库只读核验
                } // 结束当前作用域
                else ///< Qt 账号
                { // 开始处理
                    objWorker.Authenticate(strLogin,strPassword,strNick,c_bNew); ///< 原登录注册
                } // 结束当前作用域
                return Result(objWorker.m_iUser,objWorker.m_strNick,objWorker.m_strError); ///< 不传密码
            })); // 结束当前作用域
            pPassword->clear(); ///< 不保留表单密码
        }); // 结束当前作用域
        connect(&objWatch,&QFutureWatcher<Result>::finished,&objDialog,[&]() ///< 回到界面线程
        { // 开始处理
            objDialog.setEnabled(true); ///< 恢复操作
            const auto [iId,strName,strError]=objWatch.result(); ///< 取得登录结果
            if (iId<=0||!m_objStore.Open()) ///< 验证失败
            { // 开始处理
                pNote->setText(strError.isEmpty()?"无法打开账号库":strError); ///< 显示错误
                return; ///< 保留输入
            } // 结束当前作用域
            m_objStore.m_iUser=iId; ///< 设置身份
            m_objStore.m_strNick=strName;
            growth.login();
            prefs.m_bRemember=remember->isChecked();
            prefs.m_bPresence=pDiscover->isChecked();
            if (!prefs.Save()||(prefs.m_bRemember&&!ticket.remember())) {
                QMessageBox::information(&objDialog,"PineNote","登录成功，但未能保存自动登录设置。");
            }
            if (pDiscover->isChecked()&&!m_objLan.Start()) ///< 开启局域网发现
            { // 开始处理
                QMessageBox::information(&objDialog,"PineNote","未能加入局域网，请检查网卡或防火墙后重新登录。本机功能仍可使用。"); ///< 网络错误
            } // 结束当前作用域
            objDialog.accept(); ///< 登录完成
        }); // 结束当前作用域
        objDialog.exec(); ///< 等待用户
        Refresh(); ///< 更新入口
    } // 结束当前作用域

    /**
     * @brief 进入好友聊天并加载最近消息
     * @param [IN] _iPeer 好友编号
     * @param [IN] _strName 好友昵称
     * @return 无
     * @note 进入好友聊天并加载最近消息
     */
    void Chat(qint64 _iPeer,const QString &_strName)
    { // 开始处理
        const auto c_iMe=m_objStore.m_iUser; ///< 固定会话身份
        if (c_iMe<=0||_iPeer<=0||_iPeer==c_iMe) ///< 检查身份
        { // 开始处理
            return; ///< 无效会话
        } // 结束当前作用域
        PineDialog objChat(m_pSide,colors,"好友消息"); ///< 本地会话
        objChat.setWindowTitle("PineNote · "+_strName); ///< 显示对象
        objChat.resize(556,582);
        objChat.setMinimumSize(402,380);
        ResizeEdge::install(&objChat); ///< 消息区域
        auto *pBox=objChat.body; ///< 垂直布局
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
        }); ///< 文本历史
        pHistory->setObjectName("conversation");
        pHistory->setItemDelegate(new MessageDelegate(pHistory,colors));
        pHistory->setSelectionMode(QAbstractItemView::NoSelection);
        pHistory->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        pHistory->setWordWrap(true); ///< 中文长消息
        pHistory->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff); ///< 限定宽度
        pBox->addWidget(pHistory,1); ///< 主体
        auto *pRow=new QHBoxLayout(); ///< 发言栏
        pBox->addLayout(pRow); ///< 底部
        auto *pBody=new QLineEdit(&objChat); ///< 纯文本输入
        pBody->setObjectName("messageInput");
        pBody->setMaxLength(1000); ///< 旧版上限
        pBody->setPlaceholderText("输入消息，回车发送"); ///< 使用提示
        pRow->addWidget(pBody,1); ///< 可用宽度
        auto *pSend=new QPushButton("发送",&objChat);
        pSend->setEnabled(false);
        connect(pBody,&QLineEdit::textChanged,pSend,[pSend](const QString &text){
            pSend->setEnabled(!text.trimmed().isEmpty());
        }); ///< 发送按钮
        pSend->setObjectName("primary"); ///< 强调色
        pSend->setDefault(true); ///< 回车
        pRow->addWidget(pSend); ///< 放到右侧
        QString name=_strName;
        QString identity;
        QString bio;
        int rank=0;
        auto info=new QLabel(&objChat);
        info->setObjectName("helper");
        info->setWordWrap(true);
        info->hide();
        pBox->insertWidget(pBox->count()-1,info);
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
            bio=row.value(2).toString();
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
            if (inspectPeer(&objChat,colors,name,identity,bio,rank,false)!=PeerAction::Remove) {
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
        auto addMessage=[&](const QSqlQuery &row,bool prepend) {
            const bool mine=row.value(1).toLongLong()==c_iMe;
            const auto time=QDateTime::fromMSecsSinceEpoch(row.value(3).toLongLong()).toString("MM-dd HH:mm");
            auto item=new QListWidgetItem(row.value(2).toString());
            item->setData(Qt::UserRole,mine);
            item->setData(Qt::UserRole+1,(mine?"我":name)+"    "+time);
            item->setData(Qt::UserRole+2,row.value(0));
            item->setData(Qt::UserRole+3,mine?m_objStore.m_strNick:name);
            pHistory->insertItem(prepend?0:pHistory->count(),item);
        };
        auto markRead=[&]() {
            m_objStore.Run("INSERT INTO seenchat(reader,peer,lastseq) VALUES(?,?,?) ON CONFLICT(reader,peer) DO UPDATE SET lastseq=excluded.lastseq WHERE lastseq<excluded.lastseq",{c_iMe,_iPeer,last});
        };
        // 首次只取最后一页，向前翻时保持原来的消息在视口内。
        auto readOlder=[&]() {
            auto rows=m_objStore.Run("SELECT seq,sender,body,stamp FROM chat WHERE seq<? AND ((sender=? AND target=?) OR (sender=? AND target=?)) ORDER BY seq DESC LIMIT 61",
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
            auto rows=m_objStore.Run("SELECT seq,sender,body,stamp FROM chat WHERE seq>? AND ((sender=? AND target=?) OR (sender=? AND target=?)) ORDER BY seq LIMIT 100",
                {last,c_iMe,_iPeer,_iPeer,c_iMe});
            auto bar=pHistory->verticalScrollBar();
            const bool follow=bar->maximum()-bar->value()<28;
            const auto before=last;
            while (rows.next()) {
                last=rows.value(0).toLongLong();
                if (!first) {
                    first=last;
                }
                addMessage(rows,false);
            }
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
        connect(pSend,&QPushButton::clicked,&objChat,[&]() ///< 发送消息
        { // 开始处理
            if (pBody->text().trimmed().isEmpty()) ///< 空消息
            { // 开始处理
                return; ///< 保留输入框
            } // 结束当前作用域
            if (!m_objLan.Change(_iPeer,"发送",pBody->text())) ///< 权限或写入异常
            { // 开始处理
                QMessageBox::warning(&objChat,"PineNote","未能发送，请检查好友关系。"); ///< 保留草稿
                return; ///< 不清空
            } // 结束当前作用域
            pHistory->scrollToBottom();
            growth.synchronize();
            pBody->clear();
            fnRead();
            updatePeer();
            pBody->setFocus(); ///< 立即显示
        }); // 结束当前作用域
        QTimer objTimer; ///< 窗口关闭后销毁
        connect(&objTimer,&QTimer::timeout,&objChat,[&]() {
            updatePeer();
            fnRead();
        }); ///< 检查其他进程消息
        objTimer.start(1200); ///< 低频读取
        updatePeer();
        readOlder(); ///< 首次载入
        pBody->setFocus(); ///< 可直接输入
        objChat.exec(); ///< 等待关闭
        Refresh(); ///< 同步最近会话
    } // 结束当前作用域

    /**
     * @brief 显示个人资料和好友管理入口
     * @return 无
     * @note 显示个人资料和好友管理入口
     */
    void Account()
    { // 开始处理
        const qint64 c_iMe=m_objStore.m_iUser; ///< 当前身份
        if (c_iMe==0) ///< 游客
        { // 开始处理
            Login(); ///< 登录或注册
            return; ///< 等待下次进入
        } // 结束当前作用域
        PineDialog objPanel(m_pSide,colors,"好友与账号"); ///< 本机资料窗口
        objPanel.setWindowTitle("PineNote · 本机账号"); ///< 识别模式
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
        connect(edit,&QPushButton::clicked,&objPanel,[&]() {
            PineDialog form(&objPanel,colors,"个人资料");
            form.setFixedWidth(440);
            form.body->addWidget(new QLabel("昵称    ·    1–20 字",&form));
            auto name=new QLineEdit(m_objStore.m_strNick,&form);
            name->setMaxLength(20);
            form.body->addWidget(name);
            form.body->addWidget(new QLabel("个人签名    ·    仅对本机搜索用户可见",&form));
            auto bio=new QLineEdit(&form);
            bio->setMaxLength(100);
            auto row=m_objStore.Run("SELECT bio FROM users WHERE id=?",{c_iMe});
            if (row.next()) {
                bio->setText(row.value(0).toString());
            }
            row.finish();
            form.body->addWidget(bio);
            auto hint=new QLabel("更改只保存在当前版本，原版账号资料不受影响。",&form);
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
                updateName();
                Refresh();
                form.accept();
            });
            form.exec();
        });
        auto medals=new QPushButton("成就",&objPanel);
        medals->setAutoDefault(false);
        profile->addWidget(medals);
        connect(medals,&QPushButton::clicked,&objPanel,[this]() { growth.showAchievements(); });
        pBox->addLayout(profile); ///< 个人信息
        auto *pNearby=new QLabel(&objPanel); ///< 发现状态
        pNearby->setObjectName("presence");
        auto discoverRow=new QHBoxLayout;
        auto discover=new QPushButton(&objPanel);
        discover->setAutoDefault(false);
        discover->setObjectName("discoveryButton");
        discoverRow->addWidget(pNearby,1);
        discoverRow->addWidget(discover);
        pBox->addLayout(discoverRow); ///< 展示用户短码
        auto *pSearch=new QLineEdit(&objPanel); ///< 搜索好友
        pSearch->setPlaceholderText("搜索昵称、短码或 PineNote ID"); ///< 操作提示
        pSearch->setClearButtonEnabled(true);
        pBox->addWidget(pSearch);
        auto filters=new QTabBar(&objPanel);
        filters->setObjectName("socialTabs");
        filters->setDrawBase(false);
        filters->addTab("全部");
        filters->addTab("我的好友");
        filters->addTab("好友申请");
        filters->addTab("添加好友");
        pBox->addWidget(filters); ///< 搜索入口
        auto *pList=new QListWidget(&objPanel); ///< 好友和申请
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
        pBox->addWidget(pList,1); ///< 主列表
        auto *pNote=new QLabel("添加同网成员前，请核对对方的身份短码。",&objPanel); ///< 操作说明
        pNote->setObjectName("helper");
        pNote->setWordWrap(true); ///< 适配窗口
        pBox->addWidget(pNote); ///< 状态提示
        auto *pLogout=new QPushButton("退出登录",&objPanel); ///< 注销本机身份
        pLogout->setAutoDefault(false);
        profile->addWidget(pLogout); ///< 账户操作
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
        const auto fnQuery=[&]() ///< 统一搜索与关系展示
        { // 开始处理
            const int scroll=pList->verticalScrollBar()->value();
            pList->setUpdatesEnabled(false);
            pList->clear();
            const QString c_strTerm=pSearch->text().trimmed(); ///< 搜索关键字
            const int c_nCount=m_objLan.List(pList,c_strTerm); ///< 自动列出同网成员
            pNearby->setText(c_nCount<0?"开启后，同网成员可见昵称与身份短码":
                QString("同网在线  %1 人     ·     我的短码  %2").arg(c_nCount).arg(QString::fromLatin1(m_objLan.m_bufPublic.toHex().left(10))));
            discover->setText(c_nCount<0?"开启自动发现":"复制短码");
            auto objRows=m_objStore.Run("SELECT u.id,u.nick,l.accepted,l.sender,u.login,coalesce((SELECT level FROM peer_levels WHERE peer=u.id),(SELECT min(9999,1+coalesce(sum(typed),0)/1000) FROM typing_runs WHERE uid=u.id)),u.bio FROM users u LEFT JOIN links l ON (l.sender=? AND l.target=u.id) OR (l.target=? AND l.sender=u.id) WHERE u.id<>? AND (u.login NOT LIKE '@lan/%' OR l.sender IS NOT NULL) AND ((?='' AND l.sender IS NOT NULL) OR (?<>'' AND (instr(lower(u.nick),lower(?)) OR (u.login LIKE '@lan/%' AND instr(substr(u.login,6,10),lower(?))) OR CAST(u.id+100000 AS TEXT)=?))) ORDER BY l.accepted,u.id DESC LIMIT 200",{c_iMe,c_iMe,c_iMe,c_strTerm,c_strTerm,c_strTerm,c_strTerm,c_strTerm}); ///< 仅展示相关账号
            while (objRows.next()) ///< 状态分类
            { // 开始处理
                const qint64 c_iId=objRows.value(0).toLongLong(); ///< 内部编号
                const QString c_strName=objRows.value(1).toString(); ///< 昵称
                const QString c_strMode=objRows.value(2).isNull()?"申请":objRows.value(2).toBool()?"聊天":objRows.value(3).toLongLong()==c_iMe?"已申请":"收到申请"; ///< 关系状态
                const QString c_strLogin=objRows.value(4).toString(); ///< 账号类型
                const QString c_strIdentity=c_strLogin.startsWith("@lan/")?
                    (m_objLan.online(c_strLogin)?"同网在线   ·   ":"暂未连接   ·   ")+c_strLogin.mid(5,10):"本机 ID  "+QString::number(c_iId+100000); ///< 远端不使用本地编号
                auto *pItem=new QListWidgetItem(c_strName+"    "+c_strIdentity+"    "+c_strMode,pList); ///< 名片
                const auto bio=objRows.value(6).toString();
                const auto detail=bio.isEmpty()?c_strIdentity:c_strIdentity+"   ·   "+bio;
                pItem->setData(Qt::UserRole+4,detail);
                pItem->setToolTip((c_strName+"  "+detail).toHtmlEscaped());
                if (c_strMode=="聊天") {
                    pItem->setData(Qt::UserRole+5,objRows.value(5));
                }
                pItem->setData(Qt::UserRole,c_iId); ///< 操作目标
                pItem->setData(Qt::UserRole+1,c_strMode); ///< 下一步
                pItem->setData(Qt::UserRole+2,c_strName); ///< 会话标题
            } // 结束当前作用域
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
            const auto c_bufPeer=_pItem->data(Qt::UserRole+3).toByteArray(); ///< 发现阶段的公钥
            if (!c_bufPeer.isEmpty()) ///< 在线用户
            { // 开始处理
                pNote->setText(m_objLan.Invite(c_bufPeer)?"已发送好友申请":"未能申请，请检查对方是否在线"); ///< 绑定身份发送
                searchDelay.start(0);
                return; ///< 无需进入本机操作
            } // 结束当前作用域
            const qint64 c_iId=_pItem->data(Qt::UserRole).toLongLong(); ///< 好友编号
            QString strMode=_pItem->data(Qt::UserRole+1).toString(); ///< 当前状态
            const QString c_strName=_pItem->data(Qt::UserRole+2).toString(); ///< 昵称
            if (strMode=="聊天") ///< 好友
            { // 开始处理
                objPanel.accept(); ///< 关闭管理页
                Chat(c_iId,c_strName); ///< 开启会话
                return; ///< 不再更新本页
            } // 结束当前作用域
            if (strMode=="已申请") ///< 等待对方
            { // 开始处理
                return; ///< 不重复发送
            } // 结束当前作用域
            if (strMode=="收到申请") ///< 选择处理方式
            { // 开始处理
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
        connect(pLogout,&QPushButton::clicked,&objPanel,[&]() ///< 退出当前账号
        { // 开始处理
            if (!ticket.forget()||!growth.logout()) {
                pNote->setText("未能完成退出，请检查账号库并重试。");
                return;
            }
            m_objLan.Stop();
            m_objStore.m_iUser=0; ///< 清除身份
            m_objStore.m_strNick.clear(); ///< 清除昵称
            objPanel.accept(); ///< 关闭管理
        }); // 结束当前作用域
        fnQuery(); ///< 初始好友关系
        m_objLan.m_fnList=[&]() {
            if (objPanel.isVisible()&&!searchDelay.isActive()) {
                searchDelay.start(60);
            }
        }; ///< 实时更新
        objPanel.exec(); ///< 进入管理
        m_objLan.m_fnList={}; ///< 移除对栈上控件的引用
        Refresh(); ///< 清理上个账号的内容
    } // 结束当前作用域

    /**
     * @brief 按当前身份重建好友和会话
     * @return 无
     * @note 按当前身份重建好友和会话
     */
    void Refresh()
    { // 开始处理
        const auto c_iMe=m_objStore.m_iUser; ///< 当前身份
        growth.synchronize();
        // 一次查询结束后统一更新红点。
        const auto compactName=[&](QPushButton *button) {
            button->setToolTip(m_objStore.m_strNick.toHtmlEscaped());
            return button->fontMetrics().elidedText(m_objStore.m_strNick,Qt::ElideRight,114).replace("&","&&");
        };
        const auto top=compactName(m_pTop);
        const auto bottom=compactName(m_pBottom);
        m_pTop->setText(c_iMe?top:QString("登录")); ///< 顶部昵称
        m_pBottom->setText(c_iMe?"●  "+bottom:QString("登录 / 注册")); ///< 状态栏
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
                SELECT u.id,u.nick,
                  coalesce((SELECT max(seq) FROM chat WHERE sender=? AND target=u.id),0) sent,
                  coalesce((SELECT max(seq) FROM chat WHERE sender=u.id AND target=?),0) received,
                  coalesce(s.lastseq,0) seen,
                  coalesce((SELECT level FROM peer_levels WHERE peer=u.id),
                           (SELECT min(9999,1+coalesce(sum(typed),0)/1000) FROM typing_runs WHERE uid=u.id)) lvl
                FROM users u JOIN links l ON (l.sender=? AND l.target=u.id) OR (l.target=? AND l.sender=u.id)
                LEFT JOIN seenchat s ON s.reader=? AND s.peer=u.id WHERE l.accepted=1
            )
            SELECT id,nick,max(sent,received) latest,received>seen,lvl,substr(c.body,1,80)
            FROM friends LEFT JOIN chat c ON c.seq=max(sent,received) ORDER BY latest DESC,id
        )SQL",{c_iMe,c_iMe,c_iMe,c_iMe,c_iMe});
        if (!rows.isActive()) {
            return;
        }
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
                item->setData(Qt::UserRole+3,prefs.m_bAlerts&&rows.value(3).toBool());
                item->setData(Qt::UserRole+4,n?rows.value(5):QVariant());
            }
        }
        for (int n=0;n<2;++n) {
            auto list=m_pSide->m_lstContacts[n];
            while (list->count()>counts[n]) {
                delete list->takeItem(list->count()-1);
            }
            m_pSide->m_lstTitles[n]->setText(QString(n?"好友消息   %1":"好友列表   %1").arg(counts[n]));
            m_pSide->m_lstOpen[n]->setText("局域网 / 加好友");
        }
        auto objPending=m_objStore.Run("SELECT count(*) FROM links WHERE target=? AND accepted=0",{c_iMe}); ///< 收到申请
        const bool pending=objPending.next()&&objPending.value(0).toInt()>0;
        m_pSide->updateIndicators(prefs.m_bAlerts&&pending,prefs.m_bAlerts&&unread);
        if (pending) ///< 未处理
        { // 开始处理
            m_pSide->m_lstOpen[0]->setText("好友申请 ("+objPending.value(0).toString()+") / 局域网"); ///< 显示数量
        } // 结束当前作用域
        m_objPoll.start(1800); ///< 仅登录后检查
    } // 结束当前作用域
public:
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
                    if (name=="pages") {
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
        auto chatList=m_pSide->m_lstContacts[1];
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
        if (!growth.logout()) {
            return false;
        }
        m_objStore.m_iUser=2;
        growth.login();
        if (growth.xp()!=56000||!growth.logout()) {
            return false;
        }
        m_objStore.m_iUser=0;
        m_objStore.m_strNick.clear();
        Refresh();
        return saved;
    }
#endif
    /**
     * @brief 连接侧栏和账号按钮
     * @param [IN] _pSide 侧栏
     * @param [IN] _pTop 登录按钮
     * @param [IN] _pBottom 底部按钮
     * @return 无
     * @note 连接侧栏和账号按钮
     */
    SocialPanel(Sidebar *_pSide,QPushButton *_pTop,QPushButton *_pBottom,const Theme &theme,QMainWindow *window,Preferences &options):QObject(_pSide),colors(theme),prefs(options),growth(m_objStore,theme,window),m_pSide(_pSide),m_pTop(_pTop),m_pBottom(_pBottom) ///< 由侧栏管理
    { // 开始处理
        if (!_pSide||!_pTop||!_pBottom||_pSide->m_lstContacts.size()!=2) ///< 校验装配
        { // 开始处理
            return; ///< 不连接不完整界面
        } // 结束当前作用域
        for (int n=0;n<2;++n) {
            auto list=m_pSide->m_lstContacts[n];
            list->setUniformItemSizes(true);
            list->setMouseTracking(true);
            list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
            list->setItemDelegate(new ContactDelegate(list,colors,n==1));
        }
        connect(_pTop,&QPushButton::clicked,this,&SocialPanel::Account); ///< 顶部
        connect(_pBottom,&QPushButton::clicked,this,&SocialPanel::Account); ///< 底部
        for (auto *pButton:_pSide->m_lstOpen) ///< 侧栏
        { // 开始处理
            connect(pButton,&QPushButton::clicked,this,&SocialPanel::Account); ///< 打开账号
        } // 结束当前作用域
        for (auto *pList:_pSide->m_lstContacts) ///< 好友和会话
        { // 开始处理
            connect(pList,&QListWidget::itemActivated,this,[this](QListWidgetItem *_pItem) ///< 进入会话
            { // 开始处理
                if (_pItem) ///< 有效项
                { // 开始处理
                    Chat(_pItem->data(Qt::UserRole).toLongLong(),_pItem->data(Qt::UserRole+1).toString()); ///< 使用内部编号
                } // 结束当前作用域
            }); // 结束当前作用域
        } // 结束当前作用域
        auto inbox=new QTimer(this);
        inbox->setSingleShot(true);
        connect(inbox,&QTimer::timeout,this,&SocialPanel::Refresh);
        m_objLan.m_fnChange=[inbox]() {
            if (!inbox->isActive()) {
                inbox->start(60);
            }
        };
        connect(&m_objPoll,&QTimer::timeout,this,[this]() ///< 其他窗口提交时更新
        { // 开始处理
            auto objVersion=m_objStore.Run("PRAGMA data_version",{}); ///< SQLite 文件版本
            if (objVersion.next()&&m_iVersion!=objVersion.value(0).toLongLong()) ///< 有外部修改
            { // 开始处理
                m_iVersion=objVersion.value(0).toLongLong(); ///< 缓存版本
                Refresh();
                if (m_objLan.m_fnList) {
                    m_objLan.m_fnList();
                }
            } // 结束当前作用域
        }); // 结束当前作用域
    } // 结束当前作用域
}; // 结束当前作用域
#endif // _PINENOTE_SOCIALPANEL_H_
