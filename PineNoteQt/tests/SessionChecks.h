#pragma once
#include "../src/LoginTicket.h"

int checkPlatformSessions();
bool checkSessionWriteFailure(const QString &profile,const std::function<bool()> &attempt);

inline int checkSessionChanges(LocalUsers &first,LocalUsers &second) {
    if (auto result=checkPlatformSessions()) {
        return result;
    }
    LoginTicket old(first),current(second);
    if (!old.remember()) {
        return 235;
    }
    {
        QLockFile busy(QDir(DataRoot()).filePath("session.lock"));
        if (!busy.tryLock(0)||current.remember()||old.forget()) {
            return 236;
        }
    }
    if (!checkSessionWriteFailure(DataRoot(),[&current] { return current.remember(); })) {
        return 241;
    }
    auto pending=first.Run("SELECT count(*) FROM tickets",{});
    if (!pending.next()||pending.value(0).toInt()!=1) {
        return 242;
    }
    pending.finish();
    LocalUsers prior;
    LoginTicket previous(prior);
    if (!previous.restore()||prior.m_iUser!=first.m_iUser||!current.remember()||!previous.forget()) {
        return 237;
    }
    // 较早打开的窗口注销，不得覆盖之后登录的账号。
    LocalUsers latest;
    LoginTicket restored(latest);
    if (!restored.restore()||latest.m_iUser!=second.m_iUser||!old.forget()) {
        return 238;
    }
    auto count=second.Run("SELECT count(*) FROM tickets",{});
    if (!count.next()||count.value(0).toInt()!=1) {
        return 239;
    }
    count.finish();
    if (!second.Run("UPDATE tickets SET expires=0 WHERE id=?",{second.m_iUser}).isActive()||
        restored.restore()||!current.forget()||restored.restore()) {
        return 240;
    }
    return 0;
}
