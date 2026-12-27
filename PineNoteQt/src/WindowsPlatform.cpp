#include "DesktopPlatform.h"
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QSaveFile>
#include <qt_windows.h>
#include <dpapi.h>
#include <sodium.h>
#include <utility>

namespace DesktopPlatform {
const Defaults &defaults() {
    static const Defaults windows{"Microsoft YaHei UI","Consolas","Segoe UI","Windows",{
        {"Microsoft YaHei UI","微软雅黑 UI"},{"Microsoft YaHei","微软雅黑"},
        {"DengXian","等线"},{"KaiTi","楷体"},{"FangSong","仿宋"},
        {"SimSun","宋体"},{"NSimSun","新宋体"},{"SimHei","黑体"}
    }};
    return windows;
}

namespace {
constexpr int maxStoredBytes=4096;
QString sessionPath(const QString &profile) {
    return QDir(profile).filePath("session.dat");
}

// 保留原有 DPAPI 描述、用户范围和二进制格式，旧客户端的会话可以继续使用。
QByteArray protect(QByteArray bytes,bool seal) {
    DATA_BLOB input{DWORD(bytes.size()),reinterpret_cast<BYTE*>(bytes.data())};
    DATA_BLOB output{};
    const BOOL ok=seal?CryptProtectData(&input,L"PineNote",nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&output):
        CryptUnprotectData(&input,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&output);
    sodium_memzero(bytes.data(),bytes.size());
    if (!ok) {
        return {};
    }
    QByteArray result;
    if ((seal&&output.cbData<=maxStoredBytes)||(!seal&&output.cbData==sessionBytes)) {
        result=QByteArray(reinterpret_cast<char*>(output.pbData),output.cbData);
    }
    SecureZeroMemory(output.pbData,output.cbData);
    LocalFree(output.pbData);
    return result;
}
}

QByteArray readSession(const QString &profile) {
    if (profile.isEmpty()) {
        return {};
    }
    QFile file(sessionPath(profile));
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    auto data=file.read(maxStoredBytes+1);
    if (data.isEmpty()||data.size()>maxStoredBytes||file.error()!=QFileDevice::NoError) {
        return {};
    }
    return protect(std::move(data),false);
}

bool saveSession(const QString &profile,QByteArray token) {
    if (profile.isEmpty()||token.size()!=sessionBytes) {
        if (!token.isEmpty()) {
            sodium_memzero(token.data(),token.size());
        }
        return false;
    }
    const auto encrypted=protect(std::move(token),true);
    QSaveFile file(sessionPath(profile));
    return !encrypted.isEmpty()&&file.open(QIODevice::WriteOnly)&&
        file.write(encrypted)==encrypted.size()&&file.commit();
}

bool removeSession(const QString &profile) {
    if (profile.isEmpty()) {
        return false;
    }
    QFile file(sessionPath(profile));
    return !file.exists()||file.remove();
}
}
