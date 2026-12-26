/**
 * Copyright (c) 2026 zaxen
 * @file Nearby.h
 * @brief 本地组播发现及加密好友通信
 * @author zaxen
 * @version 开发中
 * @note 加入局域网发现、好友申请和确认重试
 */
#ifndef _PINENOTE_NEARBY_H_ // 头文件保护
#define _PINENOTE_NEARBY_H_ // 防止重复包含
#include "LocalUsers.h" // 账号存储

class Nearby : public QObject ///< 每个登录账号独立会话
{ // 开始处理
    LocalUsers &m_objStore; ///< 当前账号库
    QUdpSocket m_objSocket; ///< 仅本地组播
    QTimer m_objPulse; ///< 定时刷新
    QHostAddress m_objGroup=QHostAddress("239.255.84.32"); ///< 管理域组播
    QList<QNetworkInterface> m_lstNets; ///< 支持组播的接口
    QByteArray m_bufSecret; ///< 本机身份密钥
    QHash<QByteArray,qint64> m_mapSeen; ///< 最后出现时间
    QHash<QByteArray,QString> m_mapNames; ///< 在线昵称
    /**
     * @brief 检查是否属于当前直连网段
     * @param [IN] _objHost 来源地址
     * @return 同一子网返回真
     * @note 检查是否属于当前直连网段
     */
    bool OnLink(const QHostAddress &_objHost) const
    { // 开始处理
        for (const auto &objNet:m_lstNets) ///< 仅已加入的接口
        { // 开始处理
            for (const auto &objAddr:objNet.addressEntries()) ///< 比较子网
            { // 开始处理
                if (objAddr.ip().protocol()==QAbstractSocket::IPv4Protocol&&objAddr.prefixLength()>0&&_objHost.isInSubnet(objAddr.ip(),objAddr.prefixLength())) ///< 拒绝跨网段来源
                { // 开始处理
                    return true; ///< 直连地址
                } // 结束当前作用域
            } // 结束当前作用域
        } // 结束当前作用域
        return false; ///< 未匹配
    } // 结束当前作用域

    QHash<QByteArray,int> lastRank;
    int levelPulse=0;
    void shareLevels() {
        if (m_mapSeen.isEmpty()) {
            return;
        }
        // 只向已确认的联系人发加密等级，不在发现包中公开经验。
        const bool heartbeat=(++levelPulse%10)==0;
        auto peers=m_objStore.Run("SELECT u.login,min(9999,1+(SELECT coalesce(sum(typed),0) FROM typing_runs WHERE uid=?)/1000) "
            "FROM users u JOIN links l ON (l.sender=? AND l.target=u.id) OR (l.target=? AND l.sender=u.id) "
            "WHERE l.accepted=1 AND u.login LIKE '@lan/%'",{m_iUser,m_iUser,m_iUser});
        while (peers.next()) {
            const auto key=QByteArray::fromHex(peers.value(0).toString().mid(5).toLatin1());
            const int rank=peers.value(1).toInt();
            if (m_mapSeen.contains(key)&&(heartbeat||lastRank.value(key)!=rank)) {
                Send(key,"rank",QUuid::createUuid().toString(QUuid::WithoutBraces),QString::number(rank));
                lastRank.insert(key,rank);
            }
        }
    }
    QElapsedTimer m_objClock; ///< 过期计时
    quint16 m_nPort=28765; ///< 发现端口
    qint64 m_iUser=0; ///< 当前身份

    /**
     * @brief 发送当前局域网数据报
     * @param [IN] _bufPacket 完整消息
     * @return 无
     * @note 发送当前局域网数据报
     */
    void Publish(const QByteArray &_bufPacket)
    { // 开始处理
        if (_bufPacket.size()>6000||m_iUser<=0) ///< 限制报文
        { // 开始处理
            return; ///< 身份失效
        } // 结束当前作用域
#ifdef PINE_CHECK // 不向真实网络发送测试账号
        m_lstPackets.append(_bufPacket); ///< 记录真实报文
        return; ///< 仅测试
#endif // 测试结束
        for (const auto &objNet:m_lstNets) ///< 覆盖有线与无线
        { // 开始处理
            m_objSocket.setMulticastInterface(objNet); ///< 选择出口
            m_objSocket.writeDatagram(_bufPacket,m_objGroup,m_nPort); ///< 不依赖手动地址
        } // 结束当前作用域
    } // 结束当前作用域

    /**
     * @brief 封装对端专属消息
     * @param [IN] _bufPeer 对方公钥
     * @param [IN] _strOp 操作
     * @param [IN] _strId 唯一编号
     * @param [IN] _strBody 文本
     * @return 无
     * @note 封装对端专属消息
     */
    void Send(const QByteArray &_bufPeer,const QString &_strOp,const QString &_strId,const QString &_strBody={})
    { // 开始处理
        if (_bufPeer.size()!=32||m_bufSecret.size()!=32||_bufPeer==m_bufPublic) ///< 密钥长度
        { // 开始处理
            return; ///< 拒绝无效目标
        } // 结束当前作用域
        const QJsonArray c_arrData{_strOp,_strId,m_objStore.m_strNick,_strBody}; ///< 个人信息限定昵称
        const auto c_bufData=QJsonDocument(c_arrData).toJson(QJsonDocument::Compact); ///< 紧凑编码
        QByteArray bufNonce(crypto_box_NONCEBYTES,0); ///< 随机数
        randombytes_buf(bufNonce.data(),bufNonce.size()); ///< 每次重发重新生成
        QByteArray bufCipher(c_bufData.size()+crypto_box_MACBYTES,0); ///< 包含认证标签
        if (crypto_box_easy(reinterpret_cast<unsigned char*>(bufCipher.data()),reinterpret_cast<const unsigned char*>(c_bufData.constData()),c_bufData.size(),reinterpret_cast<const unsigned char*>(bufNonce.constData()),reinterpret_cast<const unsigned char*>(_bufPeer.constData()),reinterpret_cast<const unsigned char*>(m_bufSecret.constData()))==0) ///< 对端验证并解密
        { // 开始处理
            Publish("PN4D"+m_bufPublic+_bufPeer+bufNonce+bufCipher); ///< 定向密文
        } // 结束当前作用域
    } // 结束当前作用域

    /**
     * @brief 取得远端账号在本机的映射
     * @param [IN] _bufKey 公钥
     * @param [IN] _strNick 远端昵称
     * @param [IN] _bCreate 允许建立资料
     * @return 本地编号或零
     * @note 取得远端账号在本机的映射
     */
    qint64 Peer(const QByteArray &_bufKey,const QString &_strNick,bool _bCreate)
    { // 开始处理
        const auto c_strLogin="@lan/"+QString::fromLatin1(_bufKey.toHex()); ///< 与可登录名称隔离
        if (_bCreate) ///< 收发好友请求时才持久化
        { // 开始处理
            m_objStore.Run("INSERT OR IGNORE INTO users(login,nick,salt,hash) VALUES(?,?,X'',X'')",{c_strLogin,_strNick}); ///< 永远不能作为本机凭证
        } // 结束当前作用域
        auto objRow=m_objStore.Run("SELECT id FROM users WHERE login=?",{c_strLogin}); ///< 防止数字编号冲突
        return objRow.next()?objRow.value(0).toLongLong():0; ///< 无资料返回零
    } // 结束当前作用域

    QString friendship(qint64 owner,qint64 peer) {
        auto row=m_objStore.Run("SELECT body FROM lan_events WHERE owner=? AND peer=? AND status='bond'",{owner,peer});
        return row.next()?row.value(0).toString():QString("legacy");
    }

    // 解除关系只清理待发消息，保留已经写入的聊天历史和成就。
    bool clearPending(qint64 owner,qint64 peer) {
        return m_objStore.Run("DELETE FROM lan_events WHERE owner=? AND peer=? AND status='msg'",{owner,peer}).isActive()&&
            m_objStore.Run("UPDATE lan_events SET status='no',body='' WHERE owner=? AND peer=? AND status IN ('ask','in','yes','bond')",{owner,peer}).isActive();
    }

    bool finishWrite(bool success) {
        if (success&&m_objStore.Run("COMMIT",{}).isActive()) {
            return true;
        }
        m_objStore.Run("ROLLBACK",{});
        return false;
    }

    void receiveRemoval(const QByteArray &key,qint64 peer,const QString &token,const QString &bond,bool accepted,bool pending) {
        if (bond.isEmpty()||!m_objStore.Run("BEGIN IMMEDIATE",{}).isActive()) {
            return;
        }
        // 对方离线后可能重新成为好友，迟到的删除通知不得解除新的关系。
        const bool matches=accepted?friendship(m_iUser,peer)==bond:
            pending&&m_objStore.Run("SELECT 1 FROM lan_events WHERE owner=? AND peer=? AND token=? AND status='ask'",{m_iUser,peer,bond}).next();
        if (matches) {
            const bool removed=m_objStore.Run("DELETE FROM links WHERE (sender=? AND target=?) OR (target=? AND sender=?)",
                {m_iUser,peer,m_iUser,peer}).numRowsAffected()==1;
            if (!finishWrite(removed&&clearPending(m_iUser,peer))) {
                return;
            }
            lastRank.remove(key);
            Changed();
        } else {
            m_objStore.Run("ROLLBACK",{});
        }
        Send(key,"removed",token);
    }

    /**
     * @brief 处理已验证的申请或消息
     * @param [IN] _bufKey 对方身份
     * @param [IN] _arrData 操作字段
     * @return 无
     * @note 处理已验证的申请或消息
     */
    void Receive(const QByteArray &_bufKey,const QJsonArray &_arrData)
    { // 开始处理
        const QString c_strOp=_arrData.at(0).toString(); ///< 请求类型
        const QString c_strId=_arrData.at(1).toString(); ///< 消息编号
        const QString c_strName=_arrData.at(2).toString().simplified(); ///< 昵称
        const QString c_strBody=_arrData.at(3).toString(); ///< 可选消息
        if (_arrData.size()!=4||c_strId.size()!=36||QUuid(c_strId).isNull()||c_strName.isEmpty()||c_strName.size()>20) ///< 检查边界
        { // 开始处理
            return; ///< 非法消息
        } // 结束当前作用域
        const auto c_iPeer=Peer(_bufKey,c_strName,c_strOp=="ask"); ///< 按密钥区分身份
        if (!c_iPeer) ///< 未建立关系
        { // 开始处理
            return; ///< 不接收其他消息
        } // 结束当前作用域
        auto objPair=m_objStore.Run("SELECT sender,accepted FROM links WHERE (sender=? AND target=?) OR (sender=? AND target=?)",{m_iUser,c_iPeer,c_iPeer,m_iUser}); ///< 仅双方
        const bool c_bExists=objPair.next(); ///< 是否有关系
        const bool c_bFriend=c_bExists&&objPair.value(1).toBool(); ///< 已批准
        const bool c_bSent=c_bExists&&objPair.value(0).toLongLong()==m_iUser; ///< 本机发起
        objPair.finish(); ///< 释放查询
        if (c_strOp=="remove") {
            receiveRemoval(_bufKey,c_iPeer,c_strId,c_strBody,c_bFriend,c_bSent);
            return;
        }
        if (c_strOp=="removed") {
            auto done=m_objStore.Run("DELETE FROM lan_events WHERE owner=? AND peer=? AND token=? AND status='remove'",{m_iUser,c_iPeer,c_strId});
            if (done.numRowsAffected()==1&&m_fnList) {
                m_fnList();
            }
            return;
        }
        if (c_strOp=="ask") {
            auto old=m_objStore.Run("SELECT status FROM lan_events WHERE owner=? AND peer=? AND token=?",{m_iUser,c_iPeer,c_strId});
            const QString previous=old.next()?old.value(0).toString():QString();
            old.finish();
            if (previous=="no") {
                Send(_bufKey,"no",c_strId);
                return;
            }
            if (c_bFriend) {
                Send(_bufKey,"yes",c_strId,friendship(m_iUser,c_iPeer));
                return;
            }
            if (c_bSent) {
                // 双方同时申请时约定同一关系编号。
                auto outgoing=m_objStore.Run("SELECT token FROM lan_events WHERE owner=? AND peer=? AND status='ask'",{m_iUser,c_iPeer});
                if (!outgoing.next()) {
                    return;
                }
                const QString local=outgoing.value(0).toString();
                outgoing.finish();
                const QString bond=qMin(local,c_strId);
                if (!m_objStore.Run("BEGIN IMMEDIATE",{}).isActive()) {
                    return;
                }
                const bool linked=m_objStore.Run("UPDATE links SET accepted=1 WHERE sender=? AND target=? AND accepted=0",{m_iUser,c_iPeer}).numRowsAffected()==1;
                if (!finishWrite(linked&&m_objStore.Run("UPDATE lan_events SET status='bond',body=? WHERE owner=? AND peer=? AND status='ask'",
                    {bond,m_iUser,c_iPeer}).numRowsAffected()==1)) {
                    return;
                }
                Send(_bufKey,"yes",c_strId,bond);
            } else if (!c_bExists&&previous.isEmpty()) {
                if (!m_objStore.Run("BEGIN IMMEDIATE",{}).isActive()) {
                    return;
                }
                const bool added=m_objStore.Run("INSERT OR IGNORE INTO links(sender,target) VALUES(?,?)",{c_iPeer,m_iUser}).numRowsAffected()==1;
                if (!finishWrite(added&&m_objStore.Run("INSERT INTO lan_events VALUES(?,?,?,'in','')",{m_iUser,c_iPeer,c_strId}).isActive())) {
                    return;
                }
            } else {
                return;
            }
        } else if ((c_strOp=="yes"||c_strOp=="no")&&c_bSent&&!c_bFriend) {
            if (!m_objStore.Run("BEGIN IMMEDIATE",{}).isActive()) {
                return;
            }
            const bool accept=c_strOp=="yes";
            const auto bond=QUuid(c_strBody).isNull()?c_strId:c_strBody;
            const bool valid=m_objStore.Run("UPDATE lan_events SET status=?,body=? WHERE owner=? AND peer=? AND token=? AND status='ask'",
                {accept?"bond":"no",accept?bond:QString(),m_iUser,c_iPeer,c_strId}).numRowsAffected()==1;
            if (!finishWrite(valid&&m_objStore.Run(accept?"UPDATE links SET accepted=1 WHERE sender=? AND target=? AND accepted=0":
                "DELETE FROM links WHERE sender=? AND target=? AND accepted=0",{m_iUser,c_iPeer}).numRowsAffected()==1)) {
                return;
            }
        }
        else if (c_bFriend&&c_strOp=="rank") {
            const int rank=c_strBody.toInt();
            if (rank>=1&&rank<=9999) {
                auto result=m_objStore.Run("INSERT INTO peer_levels(peer,level) VALUES(?,?) ON CONFLICT(peer) DO UPDATE SET level=excluded.level WHERE level<excluded.level",{c_iPeer,rank});
                auto name=m_objStore.Run("UPDATE users SET nick=? WHERE id=? AND nick<>?",{c_strName,c_iPeer,c_strName});
                if (result.numRowsAffected()==1||name.numRowsAffected()==1) {
                    Changed();
                }
            }
            return;
        }
        else if (c_bFriend&&c_strOp=="msg"&&!c_strBody.trimmed().isEmpty()&&c_strBody.size()<=1000) ///< 只允许好友消息
        { // 开始处理
            // 收件标记和聊天记录必须一起提交。写入失败时不回执，让对方稍后重发。
            if (!m_objStore.Run("BEGIN IMMEDIATE",{}).isActive()) {
                return;
            }
            auto receipt=m_objStore.Run("INSERT OR IGNORE INTO lan_events VALUES(?,?,?,'seen','')",{m_iUser,c_iPeer,c_strId});
            const bool fresh=receipt.numRowsAffected()==1;
            const bool saved=receipt.isActive()&&(!fresh||m_objStore.Run("INSERT INTO chat(sender,target,body,stamp) VALUES(?,?,?,?)",
                {c_iPeer,m_iUser,c_strBody,QDateTime::currentMSecsSinceEpoch()}).isActive());
            if (!finishWrite(saved)) {
                return;
            }
            Send(_bufKey,"ack",c_strId);
            if (!fresh) {
                return;
            }
        }
        else if (c_bFriend&&c_strOp=="ack") ///< 已经投递
        { // 开始处理
            m_objStore.Run("DELETE FROM lan_events WHERE owner=? AND peer=? AND token=? AND status='msg'",{m_iUser,c_iPeer,c_strId}); ///< 结束重试
            return; ///< 无界面变化
        } // 结束当前作用域
        else ///< 未知操作
        { // 开始处理
            return; ///< 不改变界面
        } // 结束当前作用域
        Changed(); ///< 更新好友列表
    } // 结束当前作用域
    /**
     * @brief 读取一个数据报
     * @param [IN] _bufRaw 原始内容
     * @return 无
     * @note 读取一个数据报
     */
    void Parse(const QByteArray &_bufRaw)
    { // 开始处理
        if (m_iUser<=0||_bufRaw.size()<37||_bufRaw.size()>6000) ///< 基本边界
        { // 开始处理
            return; ///< 无效数据
        } // 结束当前作用域
        const auto c_bufKey=_bufRaw.mid(4,32); ///< 发送端
        if (c_bufKey==m_bufPublic) ///< 排除自己
        { // 开始处理
            return; ///< 组播回环
        } // 结束当前作用域
        if (_bufRaw.startsWith("PN4H")&&_bufRaw.size()<=116) ///< 在线广播
        { // 开始处理
            const auto c_strName=QString::fromUtf8(_bufRaw.mid(36)).simplified(); ///< 昵称
            if (c_strName.isEmpty()||c_strName.size()>20||(!m_mapSeen.contains(c_bufKey)&&m_mapSeen.size()>=256)) ///< 限制缓存
            { // 开始处理
                return; ///< 不加入
            } // 结束当前作用域
            const bool c_bNew=m_mapNames.value(c_bufKey)!=c_strName; ///< 首次出现
            m_mapSeen[c_bufKey]=m_objClock.elapsed(); ///< 更新在线时间
            m_mapNames[c_bufKey]=c_strName; ///< 不存入数据库
            if (c_bNew) ///< 列表改变
            { // 开始处理
                if (m_fnList) {
                    m_fnList();
                }
            } // 结束当前作用域
            return; ///< 仅作发现
        } // 结束当前作用域
        if (!_bufRaw.startsWith("PN4D")||_bufRaw.size()<109||_bufRaw.mid(36,32)!=m_bufPublic) ///< 只处理本人的密文
        { // 开始处理
            return; ///< 其他设备
        } // 结束当前作用域
        const auto *pBytes=reinterpret_cast<const unsigned char*>(_bufRaw.constData()); ///< 固定包头
        QByteArray bufText(_bufRaw.size()-108,0); ///< 去除包头和认证标签
        if (crypto_box_open_easy(reinterpret_cast<unsigned char*>(bufText.data()),pBytes+92,_bufRaw.size()-92,pBytes+68,pBytes+4,reinterpret_cast<const unsigned char*>(m_bufSecret.constData()))==0) ///< 验证后解密
        { // 开始处理
            Receive(c_bufKey,QJsonDocument::fromJson(bufText).array()); ///< 提交本机状态机
        } // 结束当前作用域
    } // 结束当前作用域

    /**
     * @brief 更新发现与重发队列
     * @return 无
     * @note 更新发现与重发队列
     */
    void Pulse()
    { // 开始处理
        Publish("PN4H"+m_bufPublic+m_objStore.m_strNick.toUtf8()); ///< 只公开昵称和公钥
        for (const auto &bufKey:m_mapSeen.keys()) ///< 清理离线设备
        { // 开始处理
            if (m_objClock.elapsed()-m_mapSeen.value(bufKey)>14000) ///< 超过四轮未出现
            { // 开始处理
                lastRank.remove(bufKey);
                m_mapSeen.remove(bufKey); ///< 移除时间
                m_mapNames.remove(bufKey); ///< 移除昵称
                if (m_fnList) {
                    m_fnList();
                }
            } // 结束当前作用域
        } // 结束当前作用域
        shareLevels();
        auto objRows=m_objStore.Run("SELECT u.login,e.status,e.token,e.body FROM lan_events e JOIN users u ON u.id=e.peer WHERE e.owner=? AND e.status<>'seen' AND e.status IN ('ask','msg','remove') ORDER BY e.rowid",{m_iUser}); ///< 只处理未完成动作
        int nSent=0; ///< 限制突发流量
        while (nSent<32&&objRows.next()) ///< 每轮有界
        { // 开始处理
            const auto c_bufKey=QByteArray::fromHex(objRows.value(0).toString().mid(5).toLatin1()); ///< 对方公钥
            if (m_mapSeen.contains(c_bufKey)) ///< 对方在线
            { // 开始处理
                Send(c_bufKey,objRows.value(1).toString(),objRows.value(2).toString(),objRows.value(3).toString()); ///< 可靠重试
                ++nSent; ///< 更新发送数
            } // 结束当前作用域
        } // 结束当前作用域
    } // 结束当前作用域

    /**
     * @brief 刷新账户窗口和侧栏
     * @return 无
     * @note 刷新账户窗口和侧栏
     */
    void Changed()
    { // 开始处理
        if (m_fnChange) ///< 已连接侧栏
        { // 开始处理
            m_fnChange(); ///< 数量变化
        } // 结束当前作用域
        if (m_fnList) ///< 面板打开
        { // 开始处理
            m_fnList(); ///< 同步列表
        } // 结束当前作用域
    } // 结束当前作用域
public: ///< 账号窗口调用
    QByteArray m_bufPublic; ///< 局域网标识
    std::function<void()> m_fnChange; ///< 同步侧栏
    std::function<void()> m_fnList; ///< 更新管理页面
    /**
     * @brief 绑定本地数据库
     * @param [IN] _objStore 账号存储
     * @return 无
     * @note 绑定本地数据库
     */
    explicit Nearby(LocalUsers &_objStore):m_objStore(_objStore) ///< 存储生命周期覆盖本对象
    { // 开始处理
        connect(&m_objPulse,&QTimer::timeout,this,&Nearby::Pulse); ///< 在线心跳
        connect(&m_objSocket,&QUdpSocket::readyRead,this,[this]() ///< 异步数据报
        { // 开始处理
            while (m_objSocket.hasPendingDatagrams()) ///< 读取本批次
            { // 开始处理
                const auto c_objPacket=m_objSocket.receiveDatagram(6001); ///< 超长消息由解析器拒绝
                if (!c_objPacket.isValid()) ///< 套接字异常
                { // 开始处理
                    break; ///< 终止本轮读取
                } // 结束当前作用域
#ifdef PINE_CHECK // 仅允许回环测试
                if (c_objPacket.senderAddress().isLoopback()) ///< 不读取真实网络
#else // 正式版
                if (c_objPacket.senderPort()==m_nPort&&OnLink(c_objPacket.senderAddress())) ///< 忽略来自其他网络的报文
#endif // 范围检查结束
                { // 开始处理
                    Parse(c_objPacket.data()); ///< 统一解析入口
                } // 结束当前作用域
            } // 结束当前作用域
        }); // 结束当前作用域
    } // 结束当前作用域
    /**
     * @brief 关闭网络
     * @return 无
     * @note 关闭网络
     */
    void Stop()
    { // 开始处理
        m_objPulse.stop(); ///< 停止心跳
        m_objSocket.close(); ///< 退出组播
        m_lstNets.clear(); ///< 清空网卡
        m_mapSeen.clear(); ///< 清除在线状态
        lastRank.clear();
        m_mapNames.clear(); ///< 清空昵称
        sodium_memzero(m_bufSecret.data(),m_bufSecret.size()); ///< 清除私钥
        m_bufSecret.clear(); ///< 释放缓冲
        m_bufPublic.clear(); ///< 释放公钥
        m_iUser=0; ///< 清除身份
    } // 结束当前作用域
    /**
     * @brief 开始自动发现
     * @param [IN] _nPort 组播端口
     * @return 是否可以组播
     * @note 开始自动发现
     */
    bool Start(quint16 _nPort=28765)
    { // 开始处理
        Stop(); ///< 切换账号前释放旧身份
        m_nPort=_nPort; ///< 生产端口固定
        m_iUser=m_objStore.m_iUser; ///< 当前登录用户
        if (m_iUser<=0)
        { // 开始处理
            return false; ///< 不启用
        } // 结束当前作用域
        QByteArray bufPub(32,0); ///< 公钥
        QByteArray bufSecret(32,0); ///< 私钥
        crypto_box_keypair(reinterpret_cast<unsigned char*>(bufPub.data()),reinterpret_cast<unsigned char*>(bufSecret.data())); ///< 新账号身份
        m_objStore.Run("INSERT OR IGNORE INTO lan_keys VALUES(?,?,?)",{m_iUser,bufPub,bufSecret}); ///< 已有身份保持稳定
        sodium_memzero(bufSecret.data(),bufSecret.size()); ///< 清理临时缓冲
        auto objKey=m_objStore.Run("SELECT pub,secret FROM lan_keys WHERE owner=?",{m_iUser}); ///< 读取持久身份
        if (!objKey.next()) ///< 写入失败
        { // 开始处理
            return false; ///< 不广播
        } // 结束当前作用域
        m_bufPublic=objKey.value(0).toByteArray(); ///< 公开身份
        m_bufSecret=objKey.value(1).toByteArray(); ///< 本机私钥
#ifdef PINE_CHECK // 不绑定实际网络
        if (!m_objSocket.bind(QHostAddress(QHostAddress::LocalHost),quint16(0))) ///< 测试仅监听回环随机端口
        { // 开始处理
            return false; ///< 无法运行传输测试
        } // 结束当前作用域
        m_objClock.start(); ///< 启动过期时钟
        Pulse(); ///< 生成发现消息
        return true; ///< 模拟传输
#endif // 测试结束
        if (m_bufPublic.size()!=32||m_bufSecret.size()!=32||!m_objSocket.bind(QHostAddress::AnyIPv4,m_nPort,QUdpSocket::ShareAddress|QUdpSocket::ReuseAddressHint)) ///< 绑定组播端口
        { // 开始处理
            return false; ///< 本地功能仍可使用
        } // 结束当前作用域
        m_objSocket.setSocketOption(QAbstractSocket::MulticastTtlOption,1); ///< 限本链路
        m_objSocket.setSocketOption(QAbstractSocket::MulticastLoopbackOption,1); ///< 支持本机多窗口
        for (const auto &objNet:QNetworkInterface::allInterfaces()) ///< 自动发现网卡
        { // 开始处理
            const auto c_fFlags=objNet.flags(); ///< 网卡状态
            if (c_fFlags.testFlag(QNetworkInterface::IsUp)&&c_fFlags.testFlag(QNetworkInterface::CanMulticast)&&!c_fFlags.testFlag(QNetworkInterface::IsLoopBack)&&m_objSocket.joinMulticastGroup(m_objGroup,objNet)) ///< 加入可用接口
            { // 开始处理
                m_lstNets.append(objNet); ///< 记录发送接口
            } // 结束当前作用域
        } // 结束当前作用域
        m_objClock.start(); ///< 记录在线时间
        m_objPulse.start(3000); ///< 三秒更新
        Pulse(); ///< 立即广播
        return !m_lstNets.isEmpty(); ///< 有可用接口
    } // 结束当前作用域

    /**
     * @brief 列出未关联的在线账号
     * @param [IN] _pList 目标列表
     * @param [IN] _strTerm 过滤词
     * @return 在线数
     * @note 列出未关联的在线账号
     */
    bool active() const {
#ifdef PINE_CHECK
        return m_iUser>0&&m_objSocket.state()==QAbstractSocket::BoundState;
#else
        return m_iUser>0&&!m_lstNets.isEmpty();
#endif
    }

    bool online(const QString &login) const {
        return active()&&login.startsWith("@lan/")&&m_mapSeen.contains(QByteArray::fromHex(login.mid(5).toLatin1()));
    }

    int List(QListWidget *_pList,const QString &_strTerm) {
        if (!_pList||!active()) {
            return -1;
        }
        // 搜索一次只读取一次关系集合，不按设备逐个查询数据库。
        auto contacts=m_objStore.Run("SELECT u.login FROM users u JOIN links l ON "
            "(l.sender=? AND l.target=u.id) OR (l.target=? AND l.sender=u.id) WHERE u.login LIKE '@lan/%' "
            "UNION SELECT u.login FROM users u JOIN lan_events e ON e.peer=u.id WHERE e.owner=? AND e.status='remove'",
            {m_iUser,m_iUser,m_iUser});
        if (!contacts.isActive()) {
            return -1;
        }
        QSet<QByteArray> saved;
        while (contacts.next()) {
            saved.insert(QByteArray::fromHex(contacts.value(0).toString().mid(5).toLatin1()));
        }
        auto keys=m_mapNames.keys();
        std::sort(keys.begin(),keys.end(),[&](const QByteArray &a,const QByteArray &b) {
            const int order=m_mapNames.value(a).compare(m_mapNames.value(b),Qt::CaseInsensitive);
            return order==0?a<b:order<0;
        });
        for (const auto &key:keys) {
            if (saved.contains(key)) {
                continue;
            }
            const auto &name=m_mapNames.value(key);
            const auto code=QString::fromLatin1(key.toHex().left(10));
            if (!name.contains(_strTerm,Qt::CaseInsensitive)&&!code.contains(_strTerm,Qt::CaseInsensitive)) {
                continue;
            }
            auto item=new QListWidgetItem(name+"   "+code+"   申请",_pList);
            item->setData(Qt::UserRole+1,"申请");
            item->setData(Qt::UserRole+2,name);
            item->setData(Qt::UserRole+4,"局域网在线   ·   "+code);
            item->setData(Qt::UserRole+3,key);
        }
        return m_mapNames.size(); ///< 在线账号数量
    } // 结束当前作用域

    /**
     * @brief 向在线用户发送好友请求
     * @param [IN] _bufPeer 公钥
     * @return 操作是否成功
     * @note 向在线用户发送好友请求
     */
    bool Invite(const QByteArray &_bufPeer)
    { // 开始处理
        if (!m_mapNames.contains(_bufPeer)) ///< 仅在线对象
        { // 开始处理
            return false; ///< 已离线
        } // 结束当前作用域
        const auto c_iPeer=Peer(_bufPeer,m_mapNames.value(_bufPeer),true); ///< 持久化映射
        return Change(c_iPeer,"申请"); ///< 发送请求
    } // 结束当前作用域
    /**
     * @brief 统一处理本机及网络操作
     * @param [IN] _iPeer 对方编号
     * @param [IN] _strOp 操作
     * @param [IN] _strBody 消息
     * @return 是否成功
     * @note 统一处理本机及网络操作
     */
    bool Change(qint64 _iPeer,const QString &_strOp,const QString &_strBody={})
    { // 开始处理
        auto objUser=m_objStore.Run("SELECT login FROM users WHERE id=?",{_iPeer}); ///< 身份路由
        if (!objUser.next()) ///< 目标不存在
        { // 开始处理
            return false; ///< 结束
        } // 结束当前作用域
        const auto c_strLogin=objUser.value(0).toString(); ///< 账号类型
        objUser.finish(); ///< 释放读锁
        if (!c_strLogin.startsWith("@lan/")) ///< 本机账号
        { // 开始处理
            return m_objStore.Change(_iPeer,_strOp,_strBody); ///< 原有逻辑
        } // 结束当前作用域
        const auto c_bufKey=QByteArray::fromHex(c_strLogin.mid(5).toLatin1()); ///< 接收方
        if (_strOp=="删除") {
            const auto owner=m_objStore.m_iUser;
            if (owner<=0||!m_objStore.Run("BEGIN IMMEDIATE",{}).isActive()) {
                return false;
            }
            const QString token=QUuid::createUuid().toString(QUuid::WithoutBraces);
            const QString bond=friendship(owner,_iPeer);
            const bool removed=m_objStore.Change(_iPeer,_strOp)&&clearPending(owner,_iPeer);
            if (!finishWrite(removed&&m_objStore.Run("INSERT INTO lan_events VALUES(?,?,?,'remove',?)",{owner,_iPeer,token,bond}).isActive())) {
                return false;
            }
            lastRank.remove(c_bufKey);
            if (m_iUser==owner) {
                Send(c_bufKey,"remove",token,bond);
            }
            return true;
        }
        if (m_iUser<=0||m_iUser!=m_objStore.m_iUser||!m_objStore.Run("BEGIN IMMEDIATE",{}).isActive()) ///< 锁定本次写入
        { // 开始处理
            return false; ///< 未就绪
        } // 结束当前作用域
        bool bOk=m_objStore.Change(_iPeer,_strOp,_strBody); ///< 本地状态
        QString strId=QUuid::createUuid().toString(QUuid::WithoutBraces); ///< 唯一请求
        QString strOp; ///< 传输操作
        if (bOk&&(_strOp=="申请"||_strOp=="发送")) ///< 新动作
        { // 开始处理
            strOp=_strOp=="申请"?"ask":"msg"; ///< 消息类型
            bOk=m_objStore.Run("INSERT INTO lan_events VALUES(?,?,?,?,?)",{m_iUser,_iPeer,strId,strOp,_strBody}).isActive(); ///< 断线重试
        } // 结束当前作用域
        else if (bOk) ///< 回应对方
        { // 开始处理
            strOp=_strOp=="同意"?"yes":"no"; ///< 申请结果
            auto objAsk=m_objStore.Run("SELECT token FROM lan_events WHERE owner=? AND peer=? AND status='in'",{m_iUser,_iPeer}); ///< 绑定请求编号
            bOk=objAsk.next(); ///< 必须有申请
            if (bOk) ///< 有效申请
            { // 开始处理
                strId=objAsk.value(0).toString(); ///< 原编号
                objAsk.finish(); ///< 释放查询
                bOk=m_objStore.Run("UPDATE lan_events SET status=?,body=? WHERE owner=? AND peer=? AND token=? AND status='in'",
                    {strOp=="yes"?"bond":"no",strOp=="yes"?strId:QString(),m_iUser,_iPeer,strId}).numRowsAffected()==1; ///< 持久化回复
            } // 结束当前作用域
        } // 结束当前作用域
        if (!bOk||!m_objStore.Run("COMMIT",{}).isActive()) ///< 同时提交
        { // 开始处理
            m_objStore.Run("ROLLBACK",{}); ///< 恢复本地状态
            return false; ///< 数据未保存
        } // 结束当前作用域
        Send(c_bufKey,strOp,strId,_strBody); ///< 立即通知对方
        return true; ///< 本机已记录
    } // 结束当前作用域
#ifdef PINE_CHECK // 隔离测试接口
    void retryForTest() { Pulse(); }
    void publishLevelsForTest() { shareLevels(); }
    QList<QByteArray> m_lstPackets; ///< 模拟链路
    /**
     * @brief 将队列交给另一份独立数据库
     * @param [IN] _objPeer 受测对端
     * @return 无
     * @note 将队列交给另一份独立数据库
     */
    void Deliver(Nearby &_objPeer)
    { // 开始处理
        for (const auto &bufMsg:std::exchange(m_lstPackets,QList<QByteArray>())) ///< 逐包传输
        { // 开始处理
            if (m_objSocket.writeDatagram(bufMsg,QHostAddress::LocalHost,_objPeer.m_objSocket.localPort())!=bufMsg.size()) ///< 仅向隔离的回环端口发送
            { // 开始处理
                return; ///< 让状态断言报告错误
            } // 结束当前作用域
            _objPeer.m_objSocket.waitForReadyRead(1200); ///< 驱动实际接收槽
        } // 结束当前作用域
    } // 结束当前作用域
#endif // 结束测试
}; // 结束当前作用域
#endif // _PINENOTE_NEARBY_H_