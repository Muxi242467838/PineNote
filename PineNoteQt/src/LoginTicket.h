#pragma once
#include "LocalUsers.h"
#include <qt_windows.h>
#include <dpapi.h>

// 只保存 Windows 当前用户保护的随机票据。SQL 库只持有票据摘要。
class LoginTicket {
    LocalUsers &db;
    QString ticketId;
    static QString path() {
        return QDir(DataRoot()).filePath("session.dat");
    }
    static QByteArray protect(QByteArray bytes,bool seal) {
        DATA_BLOB input{DWORD(bytes.size()),reinterpret_cast<BYTE*>(bytes.data())};
        DATA_BLOB output{};
        BOOL ok=seal?CryptProtectData(&input,L"PineNote",nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&output):
            CryptUnprotectData(&input,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&output);
        sodium_memzero(bytes.data(),bytes.size());
        if (!ok) {
            return {};
        }
        QByteArray result(reinterpret_cast<char*>(output.pbData),output.cbData);
        SecureZeroMemory(output.pbData,output.cbData);
        LocalFree(output.pbData);
        return result;
    }
    static QString digest(const QByteArray &token) {
        return QString::fromLatin1(QCryptographicHash::hash(token,QCryptographicHash::Sha256).toHex());
    }
    static QString readId() {
        QFile file(path());
        if (!file.open(QIODevice::ReadOnly)||file.size()<1||file.size()>4096) {
            return {};
        }
        auto token=protect(file.readAll(),false);
        const QString id=token.size()==32?digest(token):QString();
        sodium_memzero(token.data(),token.size());
        return id;
    }
public:
    explicit LoginTicket(LocalUsers &store):db(store) {}
    bool restore() {
        auto id=readId();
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
        QByteArray token(32,0);
        randombytes_buf(token.data(),token.size());
        auto id=digest(token);
        auto wrapped=protect(std::move(token),true);
        QSaveFile file(path());
        if (wrapped.isEmpty()||!file.open(QIODevice::WriteOnly)||file.write(wrapped)!=wrapped.size()) {
            return false;
        }
        const auto oldId=readId();
        const auto now=QDateTime::currentMSecsSinceEpoch();
        db.Run("DELETE FROM tickets WHERE expires<=?",{now});
        if (!db.Run("INSERT INTO tickets(sid,id,expires) VALUES(?,?,?)",{id,db.m_iUser,now+30LL*86400000}).isActive()) {
            return false;
        }
        if (!file.commit()) {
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
        if (!db.Run("DELETE FROM tickets WHERE sid=?",{ticketId}).isActive()) {
            return false;
        }
        // 其他窗口可能已登录另一个账号。
        if (readId()==ticketId) {
            QFile::remove(path());
        }
        ticketId.clear();
        return true;
    }
};