#pragma once
#include "LocalUsers.h"
#include "DesktopPlatform.h"
#include <QtCore/QLockFile>

// SQL 库只保留摘要和有效期，随机票据交给系统存储。
class LoginTicket {
    LocalUsers &db;
    QString ticketId;
    static QString lockPath(const QString &profile) {
        return QDir(profile).filePath("session.lock");
    }
    static QString digest(const QByteArray &token) {
        return QString::fromLatin1(QCryptographicHash::hash(token,QCryptographicHash::Sha256).toHex());
    }
    static QString readId(const QString &profile) {
        auto token=DesktopPlatform::readSession(profile);
        if (token.isEmpty()) {
            return {};
        }
        const auto id=token.size()==DesktopPlatform::sessionBytes?digest(token):QString();
        sodium_memzero(token.data(),token.size());
        return id;
    }
public:
    explicit LoginTicket(LocalUsers &store):db(store) {}
    bool restore() {
        auto id=readId(DataRoot());
        if (id.isEmpty()||!db.Open()) {
            return false;
        }
        auto row=db.Run("SELECT u.id,u.nick FROM users u JOIN tickets t ON t.id=u.id "
            "WHERE t.sid=? AND t.expires>? AND u.login NOT LIKE '@lan/%'",{id,QDateTime::currentMSecsSinceEpoch()});
        if (!row.next()) {
            return false;
        }
        db.m_iUser=row.value(0).toLongLong();
        db.m_strNick=row.value(1).toString();
        ticketId=id;
        return db.m_iUser>0;
    }
    bool remember() {
        if (db.m_iUser<=0) {
            return false;
        }
        const auto profile=DataRoot();
        QLockFile lock(lockPath(profile));
        // 新旧窗口切换账号时，读取旧票据与替换必须是同一段操作，不能阻塞界面。
        if (profile.isEmpty()||!lock.tryLock(0)) {
            return false;
        }
        const auto oldId=readId(profile);
        QByteArray token(DesktopPlatform::sessionBytes,0);
        randombytes_buf(token.data(),token.size());
        const auto id=digest(token);
        const auto now=QDateTime::currentMSecsSinceEpoch();
        db.Run("DELETE FROM tickets WHERE expires<=?",{now});
        if (!db.Run("INSERT INTO tickets(sid,id,expires) VALUES(?,?,?)",{id,db.m_iUser,now+30LL*86400000}).isActive()) {
            sodium_memzero(token.data(),token.size());
            return false;
        }
        if (!DesktopPlatform::saveSession(profile,std::move(token))) {
            db.Run("DELETE FROM tickets WHERE sid=?",{id});
            return false;
        }
        if (!oldId.isEmpty()) {
            db.Run("DELETE FROM tickets WHERE sid=?",{oldId});
        }
        ticketId=id;
        return true;
    }
    bool forget() {
        if (ticketId.isEmpty()) {
            return true;
        }
        const auto profile=DataRoot();
        QLockFile lock(lockPath(profile));
        if (profile.isEmpty()||!lock.tryLock(0)) {
            return false;
        }
        if (!db.Run("DELETE FROM tickets WHERE sid=?",{ticketId}).isActive()) {
            return false;
        }
        // 其他窗口可能已登录另一个账号。
        if (readId(profile)==ticketId) {
            // 数据库已撤销此票据，本地文件暂时被占用也不能阻止用户退出。
            DesktopPlatform::removeSession(profile);
        }
        ticketId.clear();
        return true;
    }
};