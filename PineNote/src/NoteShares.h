#pragma once
#include "LocalUsers.h"
#include "NoteBundle.h"

// 正文快照只保存在发送方，局域网接收端只持久化邀请信息。
class NoteShares {
    LocalUsers &store;
    static constexpr int chunk=720;
    static constexpr int batch=6;
    struct Preview {
        qint64 seq=0;
        qint64 peer=0;
        QString token;
        QByteArray key;
        QString bond;
        QByteArray hash;
        QByteArray data;
        int size=0;
        int cursor=0;
        int attempts=0;
        QElapsedTimer last;
    } incoming;
    // 连续分块请求复用同一份发送快照，避免每批都读取大 BLOB。
    QByteArray outgoing;
    QString outgoingToken;
    QString outgoingBond;
    qint64 outgoingOwner=0;
    qint64 outgoingPeer=0;
    QElapsedTimer lastRead;
    struct Confirmation {
        QString nonce;
        QString bond;
        QElapsedTimer age;
    };
    QHash<QPair<qint64,QString>,Confirmation> confirmations;

    static QByteArray digest(const QByteArray &data) {
        return QCryptographicHash::hash(data,QCryptographicHash::Sha256).toHex();
    }

    bool record(qint64 sender,qint64 target,const QString &token,const QString &name,int size,
                const QByteArray &hash,const QByteArray &data,const QString &bond,const QString &offer={}) {
        if (!store.Run("BEGIN IMMEDIATE",{}).isActive()) {
            return false;
        }
        const auto summary=QString("[只读笔记] %1").arg(name);
        auto chat=store.Run("INSERT INTO chat(sender,target,body,stamp) SELECT ?,?,?,? WHERE EXISTS("
            "SELECT 1 FROM links WHERE accepted=1 AND min(sender,target)=min(?,?) AND max(sender,target)=max(?,?))",
            {sender,target,summary,QDateTime::currentMSecsSinceEpoch(),sender,target,sender,target});
        const bool saved=chat.numRowsAffected()==1&&store.Run(
            "INSERT INTO note_shares(seq,sender,target,token,name,bytes,hash,content,bond) VALUES(?,?,?,?,?,?,?,?,?)",
            {chat.lastInsertId(),sender,target,token,name,size,hash,data,bond}).isActive();
        const bool queued=saved&&(offer.isEmpty()||store.Run("INSERT INTO lan_events VALUES(?,?,?,'note1',?)",
            {sender,target,token,offer}).isActive());
        if (queued&&store.Run("COMMIT",{}).isActive()) {
            return true;
        }
        store.Run("ROLLBACK",{});
        return false;
    }

    void request() {
        incoming.cursor=int(incoming.data.size());
        incoming.last.start();
        ++incoming.attempts;
        send(incoming.key,"read1",incoming.token,QString::number(incoming.cursor));
    }

public:
    static constexpr int limit=NoteBundle::limit;
    std::function<void(const QByteArray &,const QString &,const QString &,const QString &)> send;
    explicit NoteShares(LocalUsers &db):store(db) {}

    static bool validName(const QString &name) {
        static const QRegularExpression invalid(R"([/\\\x00-\x1f\x7f\x{202a}-\x{202e}\x{2066}-\x{2069}])");
        return !name.trimmed().isEmpty()&&name.size()<=255&&!name.contains(invalid);
    }

    bool offer(qint64 peer,const QString &name,const QByteArray &data,const QByteArray &key,const QString &bond) {
        if (!validName(name)||data.isEmpty()||data.size()>limit||store.m_iUser<=0||peer<=0||peer==store.m_iUser) {
            return false;
        }
        const auto token=QUuid::createUuid().toString(QUuid::WithoutBraces);
        const auto hash=digest(data);
        QString body;
        if (!key.isEmpty()) {
            body=QString::fromUtf8(QJsonDocument(QJsonArray{name,int(data.size()),QString::fromLatin1(hash),bond}).toJson(QJsonDocument::Compact));
        }
        if (!record(store.m_iUser,peer,token,name,int(data.size()),hash,data,bond,body)) {
            return false;
        }
        if (!key.isEmpty()) {
            send(key,"note1",token,body);
        }
        return true;
    }

    QSqlQuery lookup(qint64 seq,qint64 peer) {
        const auto me=store.m_iUser;
        return store.Run("SELECT name,bytes,content,token,hash,bond,sender FROM note_shares WHERE seq=? AND EXISTS(SELECT 1 FROM links l WHERE l.accepted=1 AND min(l.sender,l.target)=min(note_shares.sender,note_shares.target) AND max(l.sender,l.target)=max(note_shares.sender,note_shares.target)) AND "
            "((sender=? AND target=?) OR (sender=? AND target=?))",{seq,me,peer,peer,me});
    }

    bool start(qint64 seq,qint64 peer,const QByteArray &key,const QString &bond) {
        auto row=lookup(seq,peer);
        if (incoming.seq||key.size()!=32||!row.next()||row.value(6).toLongLong()!=peer||
            row.value(5).toString()!=bond||!row.value(2).isNull()) {
            return false;
        }
        incoming.bond=bond;
        incoming.seq=seq;
        incoming.peer=peer;
        incoming.key=key;
        incoming.size=row.value(1).toInt();
        incoming.token=row.value(3).toString();
        incoming.hash=row.value(4).toByteArray();
        request();
        return true;
    }

    void cancel() { incoming=Preview{}; }
    void clearSent() {
        confirmations.clear();
        outgoing.clear();
        outgoingToken.clear();
    }
    void expireSent() {
        if (lastRead.isValid()&&lastRead.elapsed()>10000) {
            outgoing.clear();
            outgoingToken.clear();
            lastRead.invalidate();
        }
    }
    // 校验完成后只移交一次，取消或关闭窗口不保留预览缓存。
    QByteArray takePreview(qint64 seq,qint64 peer) {
        if (!incoming.seq||incoming.seq!=seq||incoming.peer!=peer||incoming.data.size()!=incoming.size) {
            return {};
        }
        auto data=std::move(incoming.data);
        cancel();
        return data;
    }

    int progress() const {
        return incoming.size?int(incoming.data.size()*100/incoming.size):-1;
    }
    bool retry() {
        if (!incoming.seq||incoming.data.size()==incoming.size||(incoming.attempts>=12&&incoming.last.elapsed()>=500)) {
            return false;
        }
        if (incoming.last.elapsed()>=500) {
            request();
        }
        return true;
    }

    // Nearby 已校验发送方身份和好友关系。邀请、拉取与数据都按双方和随机编号隔离。
    bool receive(qint64 peer,const QByteArray &key,const QString &op,const QString &token,const QString &body,const QString &bond) {
        const auto me=store.m_iUser;
        const auto id=qMakePair(peer,token);
        // 两端历史好友编号可能不同。只对当前好友、当前关系下仍待送达的原始邀请作答。
        if (op=="noteCheck") {
            if (body.size()!=36||QUuid(body).isNull()) {
                return false;
            }
            auto pending=store.Run("SELECT n.name,n.bytes,n.hash FROM note_shares n JOIN lan_events e "
                "ON e.owner=n.sender AND e.peer=n.target AND e.token=n.token "
                "WHERE n.sender=? AND n.target=? AND n.token=? AND n.bond=? AND e.status='note1'",{me,peer,token,bond});
            if (pending.next()) {
                QJsonArray meta{pending.value(0).toString(),pending.value(1).toInt(),
                    QString::fromLatin1(pending.value(2).toByteArray()),body};
                send(key,"noteConfirm",token,QString::fromUtf8(QJsonDocument(meta).toJson(QJsonDocument::Compact)));
            }
            return false;
        }
        if (op=="note1"||op=="noteConfirm") {
            const auto meta=QJsonDocument::fromJson(body.toUtf8()).array();
            const auto name=meta.at(0).toString();
            const int size=meta.at(1).toInt();
            const auto hash=meta.at(2).toString().toLatin1();
            const auto tag=meta.at(3).toString();
            if (meta.size()!=4||!validName(name)||size<1||size>limit||hash.size()!=64||
                QByteArray::fromHex(hash).toHex()!=hash||tag.isEmpty()) {
                return false;
            }
            if (op=="noteConfirm") {
                const auto check=confirmations.constFind(id);
                if (check==confirmations.cend()||check->age.elapsed()>15000||check->nonce!=tag||check->bond!=bond) {
                    return false;
                }
                confirmations.remove(id);
            } else if (tag!=bond) {
                if (!confirmations.contains(id)&&confirmations.size()>=128) {
                    confirmations.erase(confirmations.begin());
                }
                auto &check=confirmations[id];
                if (!check.age.isValid()||check.age.elapsed()>15000||check.bond!=bond) {
                    check.nonce=QUuid::createUuid().toString(QUuid::WithoutBraces);
                    check.bond=bond;
                    check.age.start();
                }
                send(key,"noteCheck",token,check.nonce);
                return false;
            }
            auto old=store.Run("SELECT 1 FROM note_shares WHERE sender=? AND target=? AND token=?",{peer,me,token});
            const bool duplicate=old.next();
            old.finish();
            if (duplicate||record(peer,me,token,name,size,hash,{},bond)) {
                send(key,"noted1",token,{});
                return !duplicate;
            }
        } else if (op=="noted1") {
            store.Run("DELETE FROM lan_events WHERE owner=? AND peer=? AND token=? AND status='note1'",{me,peer,token});
        } else if (op=="read1") {
            bool ok=false;
            const int offset=body.toInt(&ok);
            if (!ok||offset<0||offset>=limit||offset%chunk) {
                return false;
            }
            if (outgoingToken!=token||outgoingOwner!=me||outgoingPeer!=peer||outgoingBond!=bond||
                !lastRead.isValid()||lastRead.elapsed()>10000) {
                auto row=store.Run("SELECT content FROM note_shares WHERE sender=? AND target=? AND token=? AND bond=?",
                    {me,peer,token,bond});
                if (!row.next()) {
                    return false;
                }
                outgoing=row.value(0).toByteArray();
                outgoingToken=token;
                outgoingOwner=me;
                outgoingPeer=peer;
                outgoingBond=bond;
            }
            lastRead.start();
            for (int pos=offset;pos<outgoing.size()&&pos<offset+chunk*batch;pos+=chunk) {
                send(key,"part1",token,QString::number(pos)+":"+QString::fromLatin1(outgoing.mid(pos,chunk).toBase64()));
            }
        } else if (op=="part1"&&incoming.seq&&incoming.peer==peer&&incoming.key==key&&incoming.token==token&&incoming.bond==bond) {
            const auto split=body.indexOf(':');
            bool ok=false;
            const int offset=body.left(split).toInt(&ok);
            if (!ok||split<1||offset>=incoming.size||offset!=incoming.data.size()) {
                return false;
            }
            const auto bytes=QByteArray::fromBase64(body.mid(split+1).toLatin1(),QByteArray::AbortOnBase64DecodingErrors);
            if (bytes.size()!=qMin(chunk,incoming.size-offset)) {
                return false;
            }
            incoming.data+=bytes;
            incoming.attempts=0;
            incoming.last.start();
            if (incoming.data.size()==incoming.size) {
                if (digest(incoming.data)!=incoming.hash||(!incoming.data.startsWith(NoteBundle::magic)&&!incoming.data.isValidUtf8())) {
                    cancel();
                }
                return false;
            }
            if (incoming.data.size()>=incoming.cursor+chunk*batch) {
                request();
            }
        }
        return false;
    }
};
