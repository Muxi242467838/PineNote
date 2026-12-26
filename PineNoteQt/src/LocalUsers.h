/**
 * Copyright (c) 2026 zaxen
 * @file LocalUsers.h
 * @brief 本机账号、好友授权及消息存储
 * @author zaxen
 * @date 2026-12-26
 * @version 开发中
 * @note 本机账号、好友授权及消息存储
 */
#ifndef _PINENOTE_LOCALUSERS_H_ // 防止重复包含
#define _PINENOTE_LOCALUSERS_H_ ///< 头文件保护
#include "Base.h" // 引入"Base.h"接口

class LocalUsers ///< 本机账户与好友数据
{ // 开始处理
    QString m_strConnection=QUuid::createUuid().toString(); ///< 每个窗口独立连接
    QSqlDatabase m_objDb; ///< 仅所属线程访问
public: ///< 本地操作
    qint64 m_iUser=0; ///< 零表示未登录
    QString m_strNick; ///< 当前显示名
    QString m_strError; ///< 最近一次失败原因
    /**
     * @brief 释放当前线程数据库连接
     * @return 无
     * @note 释放当前线程数据库连接
     */
    ~LocalUsers()
    { // 开始处理
        if (m_objDb.isValid()) ///< 已建立连接
        { // 开始处理
            m_objDb.close(); ///< 关闭数据库
            m_objDb=QSqlDatabase(); ///< 释放句柄
            QSqlDatabase::removeDatabase(m_strConnection); ///< 删除注册项
        } // 结束当前作用域
    } // 结束当前作用域
    /**
     * @brief 按需初始化独立数据目录
     * @return 是否就绪
     * @note 按需初始化独立数据目录
     */
    bool Open()
    { // 开始处理
        if (m_objDb.isOpen()) ///< 重用当前连接
        { // 开始处理
            return true; ///< 已完成
        } // 结束当前作用域
        if (!QDir().mkpath(DataRoot())||sodium_init()<0) ///< 本机存储和密码库
        { // 开始处理
            return false; ///< 初始化异常
        } // 结束当前作用域
        if (!m_objDb.isValid()) ///< 首次连接
        { // 开始处理
            m_objDb=QSqlDatabase::addDatabase("QSQLITE",m_strConnection); ///< 内置驱动
        } // 结束当前作用域
        m_objDb.setDatabaseName(QDir(DataRoot()).filePath("accounts-qt.sqlite")); ///< 不修改原版
        const auto c_lstSql=ReadText(":/schema.sql").split("--SPLIT"); ///< 复用原始结构与触发器
        if (c_lstSql.size()<10||!m_objDb.open()) ///< 资源和文件检查
        { // 开始处理
            return false; ///< 不能使用
        } // 结束当前作用域
        for (const auto &strSql:c_lstSql) ///< 分段执行
        { // 开始处理
            if (!strSql.trimmed().isEmpty()&&!QSqlQuery(strSql,m_objDb).isActive()) ///< 建表错误
            { // 开始处理
                m_objDb.close(); ///< 下次完整重试
                return false; ///< 停止
            } // 结束当前作用域
        } // 结束当前作用域
        return true; ///< 初始化完成
    } // 结束当前作用域
    /**
     * @brief 执行参数绑定查询
     * @param [IN] _strSql 固定语句
     * @param [IN] _lstValues 参数列表
     * @return 查询结果
     * @note 执行参数绑定查询
     */
    QSqlQuery Run(const QString &_strSql,const QVariantList &_lstValues)
    { // 开始处理
        QSqlQuery objQuery(m_objDb); ///< 使用独立连接
        m_strError="无法访问本机账号数据库"; ///< 默认失败提示
        if (!m_objDb.isOpen()||!objQuery.prepare(_strSql)) ///< 拒绝无效语句
        { // 开始处理
            return objQuery; ///< 无结果
        } // 结束当前作用域
        for (const auto &objValue:_lstValues) ///< 绑定所有数据
        { // 开始处理
            objQuery.addBindValue(objValue); ///< 禁止拼接用户文本
        } // 结束当前作用域
        if (objQuery.exec()) ///< 成功执行
        { // 开始处理
            m_strError.clear(); ///< 清除之前的失败
        } // 结束当前作用域
        return objQuery; ///< 交给调用方读取
    } // 结束当前作用域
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
    /**
     * @brief 验证本机身份或注册
     * @param [IN] _strLogin 登录名
     * @param [IN] _strPassword 密码
     * @param [IN] _strNick 昵称
     * @param [IN] _bRegister 注册模式
     * @return 是否成功
     * @note 验证本机身份或注册
     */
    bool Authenticate(const QString &_strLogin,const QString &_strPassword,const QString &_strNick,bool _bRegister)
    { // 开始处理
        m_iUser=0; ///< 禁止复用上次身份
        m_strNick.clear(); ///< 清空昵称
        const auto c_strLogin=_strLogin.trimmed().toLower(); ///< 沿用原版账号规范
        static const QRegularExpression s_reLogin("^[a-z][a-z0-9_]{2,31}$"); ///< 账号字符
        if (!s_reLogin.match(c_strLogin).hasMatch()||_strPassword.size()<8||_strPassword.size()>128) ///< 长度边界
        { // 开始处理
            m_strError="账号须为字母开头的 3–32 位字母、数字或下划线，密码 8–128 位"; ///< 说明要求
            return false; ///< 校验失败
        } // 结束当前作用域
        if (_bRegister&&(_strNick.trimmed().isEmpty()||_strNick.trimmed().size()>20)) ///< 昵称校验
        { // 开始处理
            m_strError="昵称需为 1–20 字"; ///< 说明长度
            return false; ///< 不能注册
        } // 结束当前作用域
        if (!Open()) ///< 初始化
        { // 开始处理
            m_strError="本地账号库初始化失败"; ///< 资源异常
            return false; ///< 不继续
        } // 结束当前作用域
        auto objUser=Run("SELECT id,nick,salt,hash FROM users WHERE login=?",{c_strLogin}); ///< 账号查询
        if (!objUser.isActive()) ///< 数据库异常
        { // 开始处理
            return false; ///< 保留错误
        } // 结束当前作用域
        const bool c_bExists=objUser.next(); ///< 查找结果
        const auto c_iId=c_bExists?objUser.value(0).toLongLong():0; ///< 内部编号
        const auto c_strName=c_bExists?objUser.value(1).toString():_strNick.trimmed(); ///< 显示名
        QByteArray bufSalt(16,0); ///< 原版盐长度
        randombytes_buf(bufSalt.data(),16); ///< 每次注册生成独立随机值
        if (c_bExists) ///< 已注册
        { // 开始处理
            bufSalt=objUser.value(2).toByteArray(); ///< 原始盐
        } // 结束当前作用域
        const auto c_bufExpected=c_bExists?objUser.value(3).toByteArray():QByteArray(); ///< 原始摘要
        objUser.finish(); ///< 计算期间释放读锁
        QByteArray bufPassword=_strPassword.toUtf8(); ///< 与旧服务编码相同
        QByteArray bufHash(32,0); ///< 原版摘要长度
        const int c_nResult=crypto_pwhash_scryptsalsa208sha256_ll(reinterpret_cast<const uint8_t*>(bufPassword.constData()),bufPassword.size(),reinterpret_cast<const uint8_t*>(bufSalt.constData()),bufSalt.size(),131072,8,1,reinterpret_cast<uint8_t*>(bufHash.data()),32); ///< 原服务参数
        sodium_memzero(bufPassword.data(),bufPassword.size()); ///< 清除临时密码
        if (c_nResult!=0) ///< 资源不足
        { // 开始处理
            m_strError="密码校验资源不足"; ///< 保留原因
            return false; ///< 禁止降级
        } // 结束当前作用域
        if (_bRegister) ///< 注册并登录
        { // 开始处理
            auto objNew=Run("INSERT OR IGNORE INTO users(login,nick,salt,hash) VALUES(?,?,?,?)",{c_strLogin,c_strName,bufSalt,bufHash}); ///< 唯一索引防并发
            if (objNew.numRowsAffected()!=1) ///< 未插入
            { // 开始处理
                if (objNew.isActive()) ///< 唯一约束
                { // 开始处理
                    m_strError="账号已注册"; ///< 修改账号名
                } // 结束当前作用域
                return false; ///< 注册失败
            } // 结束当前作用域
            m_iUser=objNew.lastInsertId().toLongLong(); ///< 获取新编号
        } // 结束当前作用域
        else if (c_bExists&&c_bufExpected.size()==32&&sodium_memcmp(bufHash.constData(),c_bufExpected.constData(),32)==0) ///< 固定长度比较
        { // 开始处理
            m_iUser=c_iId; ///< 登录成功
        } // 结束当前作用域
        else ///< 登录失败
        { // 开始处理
            m_strError="账号或密码错误"; ///< 统一失败信息
            return false; ///< 不建立会话
        } // 结束当前作用域
        m_strNick=c_strName; ///< 设置昵称
        return m_iUser>0; ///< 身份有效
    } // 结束当前作用域
    /**
     * @brief 处理申请或好友消息
     * @param [IN] _iPeer 对方编号
     * @param [IN] _strMode 操作
     * @param [IN] _strBody 消息
     * @return 是否生效
     * @note 处理申请或好友消息
     */
    bool Change(qint64 _iPeer,const QString &_strMode,const QString &_strBody={})
    { // 开始处理
        if (m_iUser<=0||_iPeer<=0||m_iUser==_iPeer) ///< 身份限制
        { // 开始处理
            return false; ///< 无效操作
        } // 结束当前作用域
        if (_strMode=="申请") ///< 不允许重复或反向重复申请
        { // 开始处理
            return Run("INSERT OR IGNORE INTO links(sender,target) VALUES(?,?)",{m_iUser,_iPeer}).numRowsAffected()==1; ///< 唯一好友对
        } // 结束当前作用域
        if (_strMode=="同意") ///< 只能处理收到的申请
        { // 开始处理
            return Run("UPDATE links SET accepted=1 WHERE target=? AND sender=? AND accepted=0",{m_iUser,_iPeer}).numRowsAffected()==1; ///< 触发首位好友
        } // 结束当前作用域
        if (_strMode=="拒绝") ///< 仅移除收到的申请
        { // 开始处理
            return Run("DELETE FROM links WHERE target=? AND sender=? AND accepted=0",{m_iUser,_iPeer}).numRowsAffected()==1; ///< 暂不添加
        } // 结束当前作用域
        if (_strMode=="删除") {
            return Run("DELETE FROM links WHERE accepted=1 AND ((sender=? AND target=?) OR (sender=? AND target=?))",
                {m_iUser,_iPeer,_iPeer,m_iUser}).numRowsAffected()==1;
        }
        if (_strMode=="发送"&&!_strBody.trimmed().isEmpty()&&_strBody.size()<=1000) ///< 原版消息长度
        { // 开始处理
            return Run("INSERT INTO chat(sender,target,body,stamp) SELECT ?,?,?,? WHERE EXISTS(SELECT 1 FROM links WHERE accepted=1 AND min(sender,target)=min(?,?) AND max(sender,target)=max(?,?))",{m_iUser,_iPeer,_strBody.trimmed(),QDateTime::currentMSecsSinceEpoch(),m_iUser,_iPeer,m_iUser,_iPeer}).numRowsAffected()==1; ///< 发送时再次验证好友关系
        } // 结束当前作用域
        return false; ///< 无效动作
    } // 结束当前作用域
    /**
     * @brief 只读核验原版账号并建立独立资料
     * @param [IN] _strLogin 账号
     * @param [IN] _strPassword 密码
     * @param [IN] _strFile 原版文件
     * @return 是否成功
     * @note 只读核验原版账号并建立独立资料
     */
    bool Legacy(const QString &_strLogin,const QString &_strPassword,const QString &_strFile)
    { // 开始处理
        m_iUser=0; ///< 清空先前身份
        m_strNick.clear(); ///< 清空显示名
        m_strError="未找到原版本机账号库"; ///< 默认失败信息
        if (!QFileInfo(_strFile).isFile()||!Open()) ///< 不创建原版文件
        { // 开始处理
            return false; ///< 缺少数据库
        } // 结束当前作用域
        LocalUsers objOld; ///< 只读辅助连接
        objOld.m_objDb=QSqlDatabase::addDatabase("QSQLITE",objOld.m_strConnection); ///< 线程独享
        objOld.m_objDb.setConnectOptions("QSQLITE_OPEN_READONLY;QSQLITE_BUSY_TIMEOUT=3000"); ///< 不写原库
        objOld.m_objDb.setDatabaseName(_strFile); ///< 限定旧账号库
        if (!objOld.m_objDb.open()) ///< 防止回退到新库
        { // 开始处理
            m_strError="无法读取原版账号库"; ///< 提示文件问题
            return false; ///< 终止
        } // 结束当前作用域
        if (!objOld.Authenticate(_strLogin,_strPassword,{},false)) ///< 复用相同校验
        { // 开始处理
            m_strError=objOld.m_strError; ///< 登录错误
            return false; ///< 不创建映射
        } // 结束当前作用域
        const QString c_strKey="@legacy/"+QString::number(objOld.m_iUser)+"/"+_strLogin.trimmed().toLower(); ///< 独立命名空间
        auto objAdd=Run("INSERT INTO users(login,nick,salt,hash) VALUES(?,?,X'',X'') ON CONFLICT(login) DO NOTHING",{c_strKey,objOld.m_strNick}); ///< 不复制口令凭证
        if (!objAdd.isActive()) ///< 映射失败
        { // 开始处理
            return false; ///< 保留错误
        } // 结束当前作用域
        auto objRow=Run("SELECT id,nick FROM users WHERE login=?",{c_strKey}); ///< 读取本地唯一身份
        if (!objRow.next()) ///< 检查映射
        { // 开始处理
            return false; ///< 不登录
        } // 结束当前作用域
        m_iUser=objRow.value(0).toLongLong(); ///< 新版内部编号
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
        return m_iUser>0; ///< 登录成功
    } // 结束当前作用域
}; // 结束当前作用域
#endif // _PINENOTE_LOCALUSERS_H_
