#pragma once
#include "Base.h"

namespace NoteImage {
// 统一解析 Windows 路径、相对路径和 file URL。网络地址不触发后台下载。
inline QString path(QString link,const QString &root) {
    link=link.trimmed();
    if (link.startsWith('<')&&link.endsWith('>')) {
        link=link.mid(1,link.size()-2);
    }
    const bool fileUrl=link.startsWith("file:",Qt::CaseInsensitive);
    auto decoded=QDir::fromNativeSeparators(fileUrl?QUrl(link).toLocalFile():QUrl::fromPercentEncoding(link.toUtf8()));
    if (decoded.isEmpty()||decoded.contains(QChar::Null)||decoded.startsWith("//")||
        decoded.contains("://")||decoded.mid(2).contains(':')||decoded.startsWith(':')) {
        return {};
    }
    const auto absolute=QDir::cleanPath(QDir(root).absoluteFilePath(decoded));
    if (absolute.startsWith("//")) {
        return {};
    }
    const QFileInfo file(absolute);
    const auto canonical=file.canonicalFilePath();
    if (canonical.isEmpty()||canonical.startsWith("//")||!file.isFile()||!file.isReadable()) {
        return {};
    }
    return canonical;
}

inline QImage read(const QString &path,qint64 budget=40000000) {
    if (path.isEmpty()||budget<=0) {
        return {};
    }
    QImageReader reader(path);
    reader.setDecideFormatFromContent(true);
    reader.setAutoTransform(true);
    const auto size=reader.size();
    if (size.isValid()&&qint64(size.width())*size.height()>budget) {
        return {};
    }
    auto image=size.isEmpty()?QImage():reader.read();
    if (image.isNull()) {
        image=DesktopPlatform::decodePicture(path,budget);
    }
    if (qint64(image.width())*image.height()>budget) {
        return {};
    }
    return image.depth()>32?image.convertToFormat(QImage::Format_ARGB32):image;
}
}
