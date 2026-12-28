// Copyright (c) 2026 zaxen
// 本地组播发现及加密好友通信。
#ifndef _PINENOTE_NEARBY_H_
#define _PINENOTE_NEARBY_H_
#include "NoteShares.h"

class Nearby : public QObject
{
    LocalUsers &m_objStore;
    QUdpSocket m_objSocket;
    QTimer m_objPulse;
    QHostAddress m_objGroup=QHostAddress("239.255.84.32");
    QList<QNetworkInterface> m_lstNets;
    QByteArray m_bufSecret;
    QHash<QByteArray,qint64> m_mapSeen;
    QHash<QByteArray,QString> m_mapNames;
    // 只接收已加入发现组的网卡所在直连网段的数据。
    bool OnLink(const QHostAddress &_objHost) const
    {
        for (const auto &objNet:m_lstNets)
        {
            for (const auto &objAddr:objNet.addressEntries())
            {
                if (objAddr.ip().protocol()==QAbstractSocket::IPv4Protocol&&objAddr.prefixLength()>0&&_objHost.isInSubnet(objAddr.ip(),objAddr.prefixLength()))
                {
                    return true;
                }
            }
        }
        return false;
    }

    QHash<QByteArray,int> lastRank;
    int levelPulse=0;
    int notePulse=0;
    void shareLevels() {
        if (m_mapSeen.isEmpty()) {
            return;
        }
        // 签名只走好友加密通道，发现包里不带签名。
        if (m_iUser!=m_objStore.m_iUser) {
            return;
        }
        auto profile=m_objStore.Run("SELECT bio FROM users WHERE id=?",{m_iUser});
        if (!profile.next()) {
            return;
        }
        const auto bio=profile.value(0).toString();
        profile.finish();
        const bool heartbeat=(++levelPulse%10)==0;
        auto peers=m_objStore.Run("SELECT u.login,min(9999,1+(SELECT coalesce(sum(typed),0) FROM typing_runs WHERE uid=?)/1000) "
            "FROM users u JOIN links l ON (l.sender=? AND l.target=u.id) OR (l.target=? AND l.sender=u.id) "
            "WHERE l.accepted=1 AND u.login LIKE '@lan/%'",{m_iUser,m_iUser,m_iUser});
        while (peers.next()) {
            const auto key=QByteArray::fromHex(peers.value(0).toString().mid(5).toLatin1());
            const int rank=peers.value(1).toInt();
            if (m_mapSeen.contains(key)&&(heartbeat||lastRank.value(key)!=rank)) {
                Send(key,"rank",QUuid::createUuid().toString(QUuid::WithoutBraces),QString::number(rank));
                Send(key,"bio1",QUuid::createUuid().toString(QUuid::WithoutBraces),bio);
                lastRank.insert(key,rank);
            }
        }
    }
    QElapsedTimer m_objClock;
    quint16 m_nPort=28765;
    qint64 m_iUser=0;

    void Publish(const QByteArray &_bufPacket)
    {
        if (_bufPacket.size()>6000||m_iUser<=0)
        {
            return;
        }
#ifdef PINE_CHECK
        // 验收时把数据报留在内存，避免向真实网络广播测试账号。
        m_lstPackets.append(_bufPacket);
        return;
#endif
        for (const auto &objNet:m_lstNets)
        {
            m_objSocket.setMulticastInterface(objNet);
            m_objSocket.writeDatagram(_bufPacket,m_objGroup,m_nPort);
        }
    }

    // 申请和聊天只交给指定公钥对应的接收方，发现包单独发送。
    void Send(const QByteArray &_bufPeer,const QString &_strOp,const QString &_strId,const QString &_strBody={})
    {
        if (_bufPeer.size()!=32||m_bufSecret.size()!=32||_bufPeer==m_bufPublic)
        {
            return;
        }
        const QJsonArray c_arrData{_strOp,_strId,m_objStore.m_strNick,_strBody};
        const auto c_bufData=QJsonDocument(c_arrData).toJson(QJsonDocument::Compact);
        QByteArray bufNonce(crypto_box_NONCEBYTES,0);
        randombytes_buf(bufNonce.data(),bufNonce.size());
        QByteArray bufCipher(c_bufData.size()+crypto_box_MACBYTES,0);
        if (crypto_box_easy(reinterpret_cast<unsigned char*>(bufCipher.data()),reinterpret_cast<const unsigned char*>(c_bufData.constData()),c_bufData.size(),reinterpret_cast<const unsigned char*>(bufNonce.constData()),reinterpret_cast<const unsigned char*>(_bufPeer.constData()),reinterpret_cast<const unsigned char*>(m_bufSecret.constData()))==0)
        {
            Publish("PN4D"+m_bufPublic+_bufPeer+bufNonce+bufCipher);
        }
    }

    // 以公钥映射本机联系人，改昵称不改变会话归属。
    qint64 Peer(const QByteArray &_bufKey,const QString &_strNick,bool _bCreate)
    {
        const auto c_strLogin="@lan/"+QString::fromLatin1(_bufKey.toHex());
        if (_bCreate)
        {
            m_objStore.Run("INSERT OR IGNORE INTO users(login,nick,salt,hash) VALUES(?,?,X'',X'')",{c_strLogin,_strNick});
        }
        auto objRow=m_objStore.Run("SELECT id FROM users WHERE login=?",{c_strLogin});
        return objRow.next()?objRow.value(0).toLongLong():0;
    }

    QString friendship(qint64 owner,qint64 peer) {
        auto row=m_objStore.Run("SELECT body FROM lan_events WHERE owner=? AND peer=? AND status='bond'",{owner,peer});
        return row.next()?row.value(0).toString():QString("legacy");
    }

    // 解除关系只清理待发消息，保留已经写入的聊天历史和成就。
    bool clearPending(qint64 owner,qint64 peer) {
        return m_objStore.Run("DELETE FROM peer_profiles WHERE owner=? AND peer=?",{owner,peer}).isActive()&&
            m_objStore.Run("DELETE FROM lan_events WHERE owner=? AND peer=? AND status IN ('msg','note1')",{owner,peer}).isActive()&&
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

    // 先核对关系和请求编号，只有好友申请可以创建新的联系人记录。
    void Receive(const QByteArray &_bufKey,const QJsonArray &_arrData)
    {
        const QString c_strOp=_arrData.at(0).toString();
        const QString c_strId=_arrData.at(1).toString();
        const QString c_strName=_arrData.at(2).toString().simplified();
        const QString c_strBody=_arrData.at(3).toString();
        if (_arrData.size()!=4||c_strId.size()!=36||QUuid(c_strId).isNull()||c_strName.isEmpty()||c_strName.size()>20)
        {
            return;
        }
        const auto c_iPeer=Peer(_bufKey,c_strName,c_strOp=="ask");
        if (!c_iPeer)
        {
            return;
        }
        auto objPair=m_objStore.Run("SELECT sender,accepted FROM links WHERE (sender=? AND target=?) OR (sender=? AND target=?)",{m_iUser,c_iPeer,c_iPeer,m_iUser});
        const bool c_bExists=objPair.next();
        const bool c_bFriend=c_bExists&&objPair.value(1).toBool();
        const bool c_bSent=c_bExists&&objPair.value(0).toLongLong()==m_iUser;
        objPair.finish();
        if (c_bFriend&&(c_strOp=="note1"||c_strOp=="noteCheck"||c_strOp=="noteConfirm"||c_strOp=="noted1"||c_strOp=="read1"||c_strOp=="part1")) {
            if (shares.receive(c_iPeer,_bufKey,c_strOp,c_strId,c_strBody,friendship(m_iUser,c_iPeer))) {
                Changed();
            }
            return;
        }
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
        // 重复的申请沿用上次答复，避免网络重发导致再次弹出请求。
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
        else if (c_bFriend&&c_strOp=="bio1") {
            if (c_strBody.size()<=100&&_arrData.at(3).isString()) {
                auto saved=m_objStore.Run("INSERT INTO peer_profiles(owner,peer,bio) VALUES(?,?,?) "
                    "ON CONFLICT(owner,peer) DO UPDATE SET bio=excluded.bio WHERE bio<>excluded.bio",
                    {m_iUser,c_iPeer,c_strBody.trimmed()});
                if (saved.numRowsAffected()==1) {
                    Changed();
                }
            }
            return;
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
        else if (c_bFriend&&c_strOp=="msg"&&!c_strBody.trimmed().isEmpty()&&c_strBody.size()<=1000)
        {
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
        else if (c_bFriend&&c_strOp=="ack")
        {
            m_objStore.Run("DELETE FROM lan_events WHERE owner=? AND peer=? AND token=? AND status='msg'",{m_iUser,c_iPeer,c_strId});
            return;
        }
        else
        {
            return;
        }
        Changed();
    }

    // 发现包只更新在线名单。定向消息通过接收方和内容校验后才进入业务处理。
    void Parse(const QByteArray &_bufRaw)
    {
        if (m_iUser<=0||_bufRaw.size()<37||_bufRaw.size()>6000)
        {
            return;
        }
        const auto c_bufKey=_bufRaw.mid(4,32);
        if (c_bufKey==m_bufPublic)
        {
            return;
        }
        if (_bufRaw.startsWith("PN4H")&&_bufRaw.size()<=116)
        {
            const auto c_strName=QString::fromUtf8(_bufRaw.mid(36)).simplified();
            if (c_strName.isEmpty()||c_strName.size()>20||(!m_mapSeen.contains(c_bufKey)&&m_mapSeen.size()>=256))
            {
                return;
            }
            const bool c_bNew=m_mapNames.value(c_bufKey)!=c_strName;
            m_mapSeen[c_bufKey]=m_objClock.elapsed();
            m_mapNames[c_bufKey]=c_strName;
            if (c_bNew)
            {
                if (m_fnList) {
                    m_fnList();
                }
            }
            return;
        }
        if (!_bufRaw.startsWith("PN4D")||_bufRaw.size()<109||_bufRaw.mid(36,32)!=m_bufPublic)
        {
            return;
        }
        const auto *pBytes=reinterpret_cast<const unsigned char*>(_bufRaw.constData());
        QByteArray bufText(_bufRaw.size()-108,0);
        if (crypto_box_open_easy(reinterpret_cast<unsigned char*>(bufText.data()),pBytes+92,_bufRaw.size()-92,pBytes+68,pBytes+4,reinterpret_cast<const unsigned char*>(m_bufSecret.constData()))==0)
        {
            Receive(c_bufKey,QJsonDocument::fromJson(bufText).array());
        }
    }

    // 心跳同时更新在线期限和等级，每轮最多重发 32 条给在线联系人。
    void Pulse()
    {
        shares.expireSent();
        Publish("PN4H"+m_bufPublic+m_objStore.m_strNick.toUtf8());
        for (const auto &bufKey:m_mapSeen.keys())
        {
            if (m_objClock.elapsed()-m_mapSeen.value(bufKey)>14000)
            {
                lastRank.remove(bufKey);
                m_mapSeen.remove(bufKey);
                m_mapNames.remove(bufKey);
                if (m_fnList) {
                    m_fnList();
                }
            }
        }
        shareLevels();
        const bool retryUnseen=(notePulse++%5)==0;
        auto objRows=m_objStore.Run("SELECT u.login,e.status,e.token,e.body FROM lan_events e JOIN users u ON u.id=e.peer WHERE e.owner=? AND e.status<>'seen' AND e.status IN ('ask','msg','remove','note1') ORDER BY (e.status='note1'),e.rowid",{m_iUser});
        int nSent=0;
        while (nSent<32&&objRows.next())
        {
            const auto c_bufKey=QByteArray::fromHex(objRows.value(0).toString().mid(5).toLatin1());
            if (m_mapSeen.contains(c_bufKey)||(retryUnseen&&objRows.value(1).toString()=="note1"))
            {
                Send(c_bufKey,objRows.value(1).toString(),objRows.value(2).toString(),objRows.value(3).toString());
                ++nSent;
            }
        }
    }

    void Changed()
    {
        if (m_fnChange)
        {
            m_fnChange();
        }
        if (m_fnList)
        {
            m_fnList();
        }
    }
public:
    NoteShares shares{m_objStore};

    bool shareNote(qint64 peer,const QString &name,const QByteArray &data) {
        auto row=m_objStore.Run("SELECT login FROM users WHERE id=?",{peer});
        if (!row.next()) {
            return false;
        }
        const auto login=row.value(0).toString();
        row.finish();
        const bool remote=login.startsWith("@lan/");
        if (remote&&(!active()||m_iUser!=m_objStore.m_iUser)) {
            return false;
        }
        const auto key=remote?QByteArray::fromHex(login.mid(5).toLatin1()):QByteArray();
        if (remote&&key.size()!=32) {
            return false;
        }
        return shares.offer(peer,name,data,key,remote?friendship(m_iUser,peer):QStringLiteral("local"));
    }

    bool receiveNote(qint64 seq,qint64 peer) {
        auto row=m_objStore.Run("SELECT login FROM users u JOIN links l ON (l.sender=? AND l.target=u.id) "
            "OR (l.target=? AND l.sender=u.id) WHERE l.accepted=1 AND u.id=?",{m_iUser,m_iUser,peer});
        if (!row.next()||m_iUser!=m_objStore.m_iUser||!active()) {
            return false;
        }
        const auto login=row.value(0).toString();
        return login.startsWith("@lan/")&&shares.start(seq,peer,QByteArray::fromHex(login.mid(5).toLatin1()),friendship(m_iUser,peer));
    }

    QByteArray m_bufPublic;
    std::function<void()> m_fnChange;
    std::function<void()> m_fnList;
    explicit Nearby(LocalUsers &_objStore):m_objStore(_objStore)
    {
        shares.send=[this](const QByteArray &key,const QString &op,const QString &token,const QString &body) {
            Send(key,op,token,body);
        };
        connect(&m_objPulse,&QTimer::timeout,this,&Nearby::Pulse);
        connect(&m_objSocket,&QUdpSocket::readyRead,this,[this]()
        {
            while (m_objSocket.hasPendingDatagrams())
            {
                const auto c_objPacket=m_objSocket.receiveDatagram(6001);
                if (!c_objPacket.isValid())
                {
                    break;
                }
#ifdef PINE_CHECK
                if (c_objPacket.senderAddress().isLoopback())
#else
                if (c_objPacket.senderPort()==m_nPort&&OnLink(c_objPacket.senderAddress()))
#endif
                {
                    Parse(c_objPacket.data());
                }
            }
        });
    }
    void Stop()
    {
        shares.cancel();
        shares.clearSent();
        notePulse=0;
        m_objPulse.stop();
        m_objSocket.close();
        m_lstNets.clear();
        m_mapSeen.clear();
        lastRank.clear();
        m_mapNames.clear();
        sodium_memzero(m_bufSecret.data(),m_bufSecret.size());
        m_bufSecret.clear();
        m_bufPublic.clear();
        m_iUser=0;
    }

    // 每个账号复用自己的局域网身份，切换网卡不影响好友关系。
    bool Start(quint16 _nPort=28765)
    {
        Stop();
        m_nPort=_nPort;
        m_iUser=m_objStore.m_iUser;
        if (m_iUser<=0)
        {
            return false;
        }
        QByteArray bufPub(32,0);
        QByteArray bufSecret(32,0);
        crypto_box_keypair(reinterpret_cast<unsigned char*>(bufPub.data()),reinterpret_cast<unsigned char*>(bufSecret.data()));
        m_objStore.Run("INSERT OR IGNORE INTO lan_keys VALUES(?,?,?)",{m_iUser,bufPub,bufSecret});
        sodium_memzero(bufSecret.data(),bufSecret.size());
        auto objKey=m_objStore.Run("SELECT pub,secret FROM lan_keys WHERE owner=?",{m_iUser});
        if (!objKey.next())
        {
            return false;
        }
        m_bufPublic=objKey.value(0).toByteArray();
        m_bufSecret=objKey.value(1).toByteArray();
#ifdef PINE_CHECK
        if (!m_objSocket.bind(QHostAddress(QHostAddress::LocalHost),quint16(0)))
        {
            return false;
        }
        m_objClock.start();
        Pulse();
        return true;
#endif
        if (m_bufPublic.size()!=32||m_bufSecret.size()!=32||!m_objSocket.bind(QHostAddress::AnyIPv4,m_nPort,QUdpSocket::ShareAddress|QUdpSocket::ReuseAddressHint))
        {
            return false;
        }
        // 限制组播在本地链路内，逐个加入可用网卡并保留成功的接口。
        m_objSocket.setSocketOption(QAbstractSocket::MulticastTtlOption,1);
        m_objSocket.setSocketOption(QAbstractSocket::MulticastLoopbackOption,1);
        for (const auto &objNet:QNetworkInterface::allInterfaces())
        {
            const auto c_fFlags=objNet.flags();
            if (c_fFlags.testFlag(QNetworkInterface::IsUp)&&c_fFlags.testFlag(QNetworkInterface::CanMulticast)&&!c_fFlags.testFlag(QNetworkInterface::IsLoopBack)&&m_objSocket.joinMulticastGroup(m_objGroup,objNet))
            {
                m_lstNets.append(objNet);
            }
        }
        m_objClock.start();
        m_objPulse.start(3000);
        Pulse();
        return !m_lstNets.isEmpty();
    }

    bool active() const {
#ifdef PINE_CHECK
        return m_iUser>0&&m_objSocket.state()==QAbstractSocket::BoundState;
#else
        return m_iUser>0&&!m_lstNets.isEmpty();
#endif
    }

    void profileChanged() {
        if (active()&&m_objStore.m_iUser==m_iUser) {
            lastRank.clear();
            shareLevels();
        }
    }

    bool online(const QString &login) const {
        return active()&&login.startsWith("@lan/")&&m_mapSeen.contains(QByteArray::fromHex(login.mid(5).toLatin1()));
    }

    // 排除已关联和正在解除关系的联系人，避免在搜索结果里重复申请。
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
        return m_mapNames.size();
    }

    bool Invite(const QByteArray &_bufPeer)
    {
        if (!m_mapNames.contains(_bufPeer))
        {
            return false;
        }
        const auto c_iPeer=Peer(_bufPeer,m_mapNames.value(_bufPeer),true);
        return Change(c_iPeer,"申请");
    }

    // 同机账号直接操作本地库。局域网操作同时记录待发事件，提交成功后再通知对端。
    bool Change(qint64 _iPeer,const QString &_strOp,const QString &_strBody={})
    {
        auto objUser=m_objStore.Run("SELECT login FROM users WHERE id=?",{_iPeer});
        if (!objUser.next())
        {
            return false;
        }
        const auto c_strLogin=objUser.value(0).toString();
        objUser.finish();
        if (!c_strLogin.startsWith("@lan/"))
        {
            return m_objStore.Change(_iPeer,_strOp,_strBody);
        }
        const auto c_bufKey=QByteArray::fromHex(c_strLogin.mid(5).toLatin1());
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
        if (m_iUser<=0||m_iUser!=m_objStore.m_iUser||!m_objStore.Run("BEGIN IMMEDIATE",{}).isActive())
        {
            return false;
        }
        bool bOk=m_objStore.Change(_iPeer,_strOp,_strBody);
        QString strId=QUuid::createUuid().toString(QUuid::WithoutBraces);
        QString strOp;
        if (bOk&&(_strOp=="申请"||_strOp=="发送"))
        {
            strOp=_strOp=="申请"?"ask":"msg";
            bOk=m_objStore.Run("INSERT INTO lan_events VALUES(?,?,?,?,?)",{m_iUser,_iPeer,strId,strOp,_strBody}).isActive();
        }
        else if (bOk)
        {
            strOp=_strOp=="同意"?"yes":"no";
            auto objAsk=m_objStore.Run("SELECT token FROM lan_events WHERE owner=? AND peer=? AND status='in'",{m_iUser,_iPeer});
            bOk=objAsk.next();
            if (bOk)
            {
                strId=objAsk.value(0).toString();
                objAsk.finish();
                bOk=m_objStore.Run("UPDATE lan_events SET status=?,body=? WHERE owner=? AND peer=? AND token=? AND status='in'",
                    {strOp=="yes"?"bond":"no",strOp=="yes"?strId:QString(),m_iUser,_iPeer,strId}).numRowsAffected()==1;
            }
        }
        if (!bOk||!m_objStore.Run("COMMIT",{}).isActive())
        {
            m_objStore.Run("ROLLBACK",{});
            return false;
        }
        Send(c_bufKey,strOp,strId,_strBody);
        return true;
    }
#ifdef PINE_CHECK
    void retryForTest() { Pulse(); }
    void publishLevelsForTest() { shareLevels(); }
    QList<QByteArray> m_lstPackets;
    // 通过本机回环投递缓存的数据报，复用正式版的接收流程。
    void Deliver(Nearby &_objPeer)
    {
        for (const auto &bufMsg:std::exchange(m_lstPackets,QList<QByteArray>()))
        {
            if (m_objSocket.writeDatagram(bufMsg,QHostAddress::LocalHost,_objPeer.m_objSocket.localPort())!=bufMsg.size())
            {
                return;
            }
            _objPeer.m_objSocket.waitForReadyRead(1200);
        }
    }
#endif
};
#endif // _PINENOTE_NEARBY_H_