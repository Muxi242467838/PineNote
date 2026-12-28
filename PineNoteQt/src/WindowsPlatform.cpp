#include "DesktopPlatform.h"
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QSaveFile>
#include <qt_windows.h>
#include <QtCore/qscopeguard.h>
#include <objbase.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <dpapi.h>
#include <sodium.h>
#include <utility>

namespace DesktopPlatform {
// 窗口区域与描边都使用同一组物理像素。成功后窗口区域归系统所有。
QRegion clipWindow(quintptr handle,int radius,int thickness) {
    auto hwnd=reinterpret_cast<HWND>(handle);
    RECT bounds{};
    if (!hwnd||!GetWindowRect(hwnd,&bounds)||IsIconic(hwnd)) {
        return {};
    }
    if (radius<=0||IsZoomed(hwnd)) {
        SetWindowRgn(hwnd,nullptr,TRUE);
        return {};
    }
    const int width=bounds.right-bounds.left;
    const int height=bounds.bottom-bounds.top;
    radius=qMin(radius,qMin(width,height)/2);
    if (radius<=thickness) {
        return {};
    }
    auto rounded=[&](int inset) {
        const int diameter=2*(radius-inset);
        return CreateRoundRectRgn(inset,inset,width+1-inset,height+1-inset,diameter,diameter);
    };
    HRGN outer=rounded(0);
    if (!outer) {
        return {};
    }
    QRegion border;
    if (thickness>0) {
        if (HRGN inner=rounded(thickness)) {
            border=QRegion::fromHRGN(outer)-QRegion::fromHRGN(inner);
            DeleteObject(inner);
        }
    }
    if (!SetWindowRgn(hwnd,outer,TRUE)) {
        DeleteObject(outer);
        return {};
    }
    return border;
}

// Qt 没有对应插件时使用 Windows 已安装的图像解码器，只取第一帧。
QImage decodePicture(const QString &path,qint64 budget) {
    const auto init=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    if (FAILED(init)&&init!=RPC_E_CHANGED_MODE) {
        return {};
    }
    const auto cleanup=qScopeGuard([init] {
        if (SUCCEEDED(init)) {
            CoUninitialize();
        }
    });
    using Microsoft::WRL::ComPtr;
    ComPtr<IWICImagingFactory> factory;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICFormatConverter> converter;
    UINT width=0;
    UINT height=0;
    const auto native=QDir::toNativeSeparators(path).toStdWString();
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(factory.GetAddressOf())))||
        FAILED(factory->CreateDecoderFromFilename(native.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnDemand,&decoder))||
        FAILED(decoder->GetFrame(0,&frame))||FAILED(frame->GetSize(&width,&height))||
        !width||!height||quint64(width)*height>quint64(budget)||
        FAILED(factory->CreateFormatConverter(&converter))||
        FAILED(converter->Initialize(frame.Get(),GUID_WICPixelFormat32bppRGBA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom))) {
        return {};
    }
    QImage image(int(width),int(height),QImage::Format_RGBA8888);
    if (image.isNull()||FAILED(converter->CopyPixels(nullptr,UINT(image.bytesPerLine()),UINT(image.sizeInBytes()),image.bits()))) {
        return {};
    }
    return image;
}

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
