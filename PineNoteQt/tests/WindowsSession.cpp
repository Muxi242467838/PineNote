#include "../src/DesktopPlatform.h"
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QTemporaryDir>
#include <qt_windows.h>
#include <dpapi.h>
#include <functional>

// 只在隔离测试目录模拟文件被设为只读。先还原属性，再校验结果。
bool checkSessionWriteFailure(const QString &profile,const std::function<bool()> &attempt) {
    QFile file(QDir(profile).filePath("session.dat"));
    if (profile.isEmpty()||profile!=qEnvironmentVariable("PINE_QT_DATA")||!file.exists()) {
        return false;
    }
    const auto original=file.permissions();
    auto readOnly=original;
    readOnly&=~(QFileDevice::WriteOwner|QFileDevice::WriteUser|QFileDevice::WriteGroup|QFileDevice::WriteOther);
    if (!file.setPermissions(readOnly)) {
        return false;
    }
    const bool saved=attempt();
    return file.setPermissions(original)&&!saved;
}

// 用旧版相同的系统调用在临时目录生成样本，避免只验证新接口能够自读。
int checkPlatformSessions() {
    QTemporaryDir temp;
    if (!temp.isValid()) {
        return 225;
    }
    const auto profile=temp.path();
    const auto path=QDir(profile).filePath("session.dat");
    auto write=[&](const QByteArray &data) {
        QFile file(path);
        return file.open(QIODevice::WriteOnly)&&file.write(data)==data.size();
    };
    QByteArray old(32,'A');
    DATA_BLOB input{DWORD(old.size()),reinterpret_cast<BYTE*>(old.data())};
    DATA_BLOB output{};
    if (!CryptProtectData(&input,L"PineNote",nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&output)) {
        return 226;
    }
    const QByteArray saved(reinterpret_cast<char*>(output.pbData),output.cbData);
    LocalFree(output.pbData);
    if (!write(saved)||DesktopPlatform::readSession(profile)!=old) {
        return 227;
    }
    if (DesktopPlatform::saveSession(profile,QByteArray("short"))||DesktopPlatform::readSession(profile)!=old) {
        return 228;
    }
    const QByteArray next(32,'B');
    if (!DesktopPlatform::saveSession(profile,next)||DesktopPlatform::readSession(profile)!=next) {
        return 229;
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return 230;
    }
    auto encrypted=file.readAll();
    file.close();
    if (encrypted.isEmpty()||encrypted.contains(next)) {
        return 231;
    }
    DATA_BLOB check{DWORD(encrypted.size()),reinterpret_cast<BYTE*>(encrypted.data())};
    if (!CryptUnprotectData(&check,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&output)) {
        return 232;
    }
    const bool compatible=QByteArrayView(reinterpret_cast<char*>(output.pbData),output.cbData)==next;
    SecureZeroMemory(output.pbData,output.cbData);
    LocalFree(output.pbData);
    if (!compatible||!write(old)||!DesktopPlatform::readSession(profile).isEmpty()||
        !write(QByteArray(4097,'X'))||!DesktopPlatform::readSession(profile).isEmpty()) {
        return 233;
    }
    if (!DesktopPlatform::removeSession(profile)||file.exists()||!QDir().mkdir(path)||
        DesktopPlatform::saveSession(profile,next)) {
        return 234;
    }
    return 0;
}
