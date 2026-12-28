// Copyright (c) 2026 zaxen
// 本机账号、好友授权及消息存储。
#ifndef _PINENOTE_LOCALUSERS_H_
#define _PINENOTE_LOCALUSERS_H_
#include "Base.h"

class LocalUsers
{
    QString m_strConnection=QUuid::createUuid().toString();
    QSqlDatabase m_objDb;
public:
    qint64 m_iUser=0;
    QString m_strNick;
    QString m_strError;
    // 先释放当前连接的句柄，再从 Qt 的连接表中移除它。
    ~LocalUsers()
    {
        if (m_objDb.isValid())
        {
            m_objDb.close();
            m_objDb=QSqlDatabase();
            QSqlDatabase::removeDatabase(m_strConnection);
        }
    }

    // 各线程使用自己的连接，初始化表结构失败时关闭连接以便重试。
    bool Open()
    {
        if (m_objDb.isOpen())
        {
            return true;
        }
        if (!QDir().mkpath(DataRoot())||sodium_init()<0)
        {
            return false;
        }
        if (!m_objDb.isValid())
        {
            m_objDb=QSqlDatabase::addDatabase("QSQLITE",m_strConnection);
        }
        m_objDb.setDatabaseName(QDir(DataRoot()).filePath("accounts-qt.sqlite"));
        const auto c_lstSql=ReadText(":/schema.sql").split("--SPLIT");
        if (c_lstSql.size()<10||!m_objDb.open())
        {
            return false;
        }
        for (const auto &strSql:c_lstSql)
        {
            if (!strSql.trimmed().isEmpty()&&!QSqlQuery(strSql,m_objDb).isActive())
            {
                m_objDb.close();
                return false;
            }
        }
        return true;
    }
    QSqlQuery Run(const QString &_strSql,const QVariantList &_lstValues)
    {
        QSqlQuery objQuery(m_objDb);
        m_strError="无法访问本机账号数据库";
        if (!m_objDb.isOpen()||!objQuery.prepare(_strSql))
        {
            return objQuery;
        }
        for (const auto &objValue:_lstValues)
        {
            objQuery.addBindValue(objValue);
        }
        if (objQuery.exec())
        {
            m_strError.clear();
        }
        return objQuery;
    }
    // 局域网联系人的签名按接收账号隔离，本机账号继续使用自己的资料。
    QString peerBio(qint64 peer) {
        auto row=Run("SELECT bio FROM peer_profiles WHERE owner=? AND peer=?",{m_iUser,peer});
        return row.next()?row.value(0).toString():QString();
    }

    bool saveProfile(const QString &nick,const QString &bio) {
        const auto name=nick.simplified();
        if (!m_iUser || name.isEmpty() || name.size()>20 || bio.size()>100) {
            return false;
        }
        auto result=Run("UPDATE users SET nick=?,bio=? WHERE id=?",{name,bio.trimmed(),m_iUser});
        if (result.numRowsAffected()!=1) {
            return false;
        }
        m_strNick=name;
        return true;
    }

    // 切换账号时先清空旧身份，验证成功后才允许访问个人数据。
    bool Authenticate(const QString &_strLogin,const QString &_strPassword,const QString &_strNick,bool _bRegister)
    {
        m_iUser=0;
        m_strNick.clear();
        const auto c_strLogin=_strLogin.trimmed().toLower();
        static const QRegularExpression s_reLogin("^[a-z][a-z0-9_]{2,31}$");
        if (!s_reLogin.match(c_strLogin).hasMatch()||_strPassword.size()<8||_strPassword.size()>128)
        {
            m_strError="账号须为字母开头的 3–32 位字母、数字或下划线，密码 8–128 位";
            return false;
        }
        if (_bRegister&&(_strNick.trimmed().isEmpty()||_strNick.trimmed().size()>20))
        {
            m_strError="昵称需为 1–20 字";
            return false;
        }
        if (!Open())
        {
            m_strError="本地账号库初始化失败";
            return false;
        }
        auto objUser=Run("SELECT id,nick,salt,hash FROM users WHERE login=?",{c_strLogin});
        if (!objUser.isActive())
        {
            return false;
        }
        const bool c_bExists=objUser.next();
        const auto c_iId=c_bExists?objUser.value(0).toLongLong():0;
        const auto c_strName=c_bExists?objUser.value(1).toString():_strNick.trimmed();
        // 新账号随机生成盐，已有账号沿用注册时的盐和原版校验参数。
        QByteArray bufSalt(16,0);
        randombytes_buf(bufSalt.data(),16);
        if (c_bExists)
        {
            bufSalt=objUser.value(2).toByteArray();
        }
        const auto c_bufExpected=c_bExists?objUser.value(3).toByteArray():QByteArray();
        objUser.finish();
        QByteArray bufPassword=_strPassword.toUtf8();
        QByteArray bufHash(32,0);
        const int c_nResult=crypto_pwhash_scryptsalsa208sha256_ll(reinterpret_cast<const uint8_t*>(bufPassword.constData()),bufPassword.size(),reinterpret_cast<const uint8_t*>(bufSalt.constData()),bufSalt.size(),131072,8,1,reinterpret_cast<uint8_t*>(bufHash.data()),32);
        sodium_memzero(bufPassword.data(),bufPassword.size());
        if (c_nResult!=0)
        {
            m_strError="密码校验资源不足";
            return false;
        }
        if (_bRegister)
        {
            auto objNew=Run("INSERT OR IGNORE INTO users(login,nick,salt,hash) VALUES(?,?,?,?)",{c_strLogin,c_strName,bufSalt,bufHash});
            if (objNew.numRowsAffected()!=1)
            {
                if (objNew.isActive())
                {
                    m_strError="账号已注册";
                }
                return false;
            }
            m_iUser=objNew.lastInsertId().toLongLong();
        }
        else if (c_bExists&&c_bufExpected.size()==32&&sodium_memcmp(bufHash.constData(),c_bufExpected.constData(),32)==0)
        {
            m_iUser=c_iId;
        }
        else
        {
            m_strError="账号或密码错误";
            return false;
        }
        m_strNick=c_strName;
        return m_iUser>0;
    }

    // 申请只能由接收方处理。发送消息时在同一条语句里检查好友关系。
    bool Change(qint64 _iPeer,const QString &_strMode,const QString &_strBody={})
    {
        if (m_iUser<=0||_iPeer<=0||m_iUser==_iPeer)
        {
            return false;
        }
        if (_strMode=="申请")
        {
            return Run("INSERT OR IGNORE INTO links(sender,target) VALUES(?,?)",{m_iUser,_iPeer}).numRowsAffected()==1;
        }
        if (_strMode=="同意")
        {
            return Run("UPDATE links SET accepted=1 WHERE target=? AND sender=? AND accepted=0",{m_iUser,_iPeer}).numRowsAffected()==1;
        }
        if (_strMode=="拒绝")
        {
            return Run("DELETE FROM links WHERE target=? AND sender=? AND accepted=0",{m_iUser,_iPeer}).numRowsAffected()==1;
        }
        if (_strMode=="删除") {
            return Run("DELETE FROM links WHERE accepted=1 AND ((sender=? AND target=?) OR (sender=? AND target=?))",
                {m_iUser,_iPeer,_iPeer,m_iUser}).numRowsAffected()==1;
        }
        if (_strMode=="发送"&&!_strBody.trimmed().isEmpty()&&_strBody.size()<=1000)
        {
            return Run("INSERT INTO chat(sender,target,body,stamp) SELECT ?,?,?,? WHERE EXISTS(SELECT 1 FROM links WHERE accepted=1 AND min(sender,target)=min(?,?) AND max(sender,target)=max(?,?))",{m_iUser,_iPeer,_strBody.trimmed(),QDateTime::currentMSecsSinceEpoch(),m_iUser,_iPeer,m_iUser,_iPeer}).numRowsAffected()==1;
        }
        return false;
    }

    // 旧账号库只读打开，验证后把本机资料和后续写作记录放在 Qt 版数据库。
    bool Legacy(const QString &_strLogin,const QString &_strPassword,const QString &_strFile)
    {
        m_iUser=0;
        m_strNick.clear();
        m_strError="未找到原版本机账号库";
        if (!QFileInfo(_strFile).isFile()||!Open())
        {
            return false;
        }
        LocalUsers objOld;
        objOld.m_objDb=QSqlDatabase::addDatabase("QSQLITE",objOld.m_strConnection);
        objOld.m_objDb.setConnectOptions("QSQLITE_OPEN_READONLY;QSQLITE_BUSY_TIMEOUT=3000");
        objOld.m_objDb.setDatabaseName(_strFile);
        if (!objOld.m_objDb.open())
        {
            m_strError="无法读取原版账号库";
            return false;
        }
        if (!objOld.Authenticate(_strLogin,_strPassword,{},false))
        {
            m_strError=objOld.m_strError;
            return false;
        }
        // 旧版编号和登录名共同标识身份，避免与 Qt 版同名账号混用。
        const QString c_strKey="@legacy/"+QString::number(objOld.m_iUser)+"/"+_strLogin.trimmed().toLower();
        auto objAdd=Run("INSERT INTO users(login,nick,salt,hash) VALUES(?,?,X'',X'') ON CONFLICT(login) DO NOTHING",{c_strKey,objOld.m_strNick});
        if (!objAdd.isActive())
        {
            return false;
        }
        auto objRow=Run("SELECT id,nick FROM users WHERE login=?",{c_strKey});
        if (!objRow.next())
        {
            return false;
        }
        m_iUser=objRow.value(0).toLongLong();
        m_strNick=objRow.value(1).toString();
        objRow.finish();
        // 原版记录作为单独的基线，本机每次验证取最大值，避免重复登录时累加。
        auto oldXp=objOld.Run("SELECT coalesce(sum(typed),0) FROM typing_runs WHERE uid=?",{objOld.m_iUser});
        if (oldXp.next()&&oldXp.value(0).toLongLong()>0) {
            Run("INSERT INTO typing_runs(uid,run_id,typed) VALUES(?,'original',?) ON CONFLICT(uid,run_id) DO UPDATE SET typed=max(typed,excluded.typed)",{m_iUser,oldXp.value(0)});
        }
        auto oldFlags=objOld.Run("SELECT flags FROM social_awards WHERE uid=?",{objOld.m_iUser});
        if (oldFlags.next()) {
            Run("INSERT INTO social_awards(uid,flags) VALUES(?,?) ON CONFLICT(uid) DO UPDATE SET flags=flags|excluded.flags",{m_iUser,oldFlags.value(0)});
        }
        return m_iUser>0;
    }
};
#endif // _PINENOTE_LOCALUSERS_H_
