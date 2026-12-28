#pragma once
#include "CodeFence.h"
#include "NoteImage.h"

namespace NoteBundle {
inline constexpr int textLimit=2*1024*1024;
inline constexpr int limit=12*1024*1024;
inline constexpr int maxPictures=24;
inline constexpr qint64 maxPixels=40000000;
inline const QByteArray magic=QByteArray::fromHex("ff504e4901");

struct Pictures {
    QMap<QString,QString> files;
    int skipped=0;
    int limited=0;
    QSet<QString> outside;
};

// 单独标记目录外的图片，发送前需要用户核对。
inline Pictures collect(const QByteArray &text,const QString &root) {
    Pictures result;
    if (!text.contains("![")) {
        return result;
    }
    const auto assets=QDir::cleanPath(QDir(DataRoot()).absoluteFilePath("assets"));
    const auto dir=QDir::cleanPath(QDir(root).absolutePath());
    const QRegularExpression image(R"(^!\[[^\]]*\]\((.+)\)$)");
    QSet<QString> seen;
    int fence=0;
    for (const auto &raw:QString::fromUtf8(text).split('\n')) {
        const auto line=raw.trimmed();
        if (fence) {
            if (CodeFence::closing(line,fence)) {
                fence=0;
            }
            continue;
        }
        fence=CodeFence::opening(line);
        if (fence||!line.startsWith("![")) {
            continue;
        }
        const auto link=image.match(line).captured(1);
        if (link.isEmpty()||seen.contains(link)) {
            continue;
        }
        seen.insert(link);
        if (link.size()>2048||result.files.size()>=maxPictures) {
            ++result.limited;
            continue;
        }
        const auto path=NoteImage::path(link,root);
        if (path.isEmpty()) {
            ++result.skipped;
            continue;
        }
        if (!path.startsWith(assets+"/")&&(root.isEmpty()||!path.startsWith(dir+"/"))) {
            result.outside.insert(path);
        }
        result.files.insert(link,path);
    }
    return result;
}

struct Package {
    QByteArray bytes;
    QList<QImage> thumbnails;
    QString error;
    QStringList paths;
};

// 只传重新编码的可见像素，不复制原始文件、EXIF 或旁边的其他资源。
inline Package pack(QByteArray text,Pictures pictures) {
    if (pictures.files.isEmpty()) {
        return {text,{},{}};
    }
    QJsonArray header{int(text.size())};
    auto bytes=text;
    qint64 remaining=maxPixels;
    QList<QImage> thumbs;
    QStringList paths;
    for (auto it=pictures.files.cbegin();it!=pictures.files.cend();++it) {
        const auto image=NoteImage::read(it.value(),remaining).convertToFormat(QImage::Format_RGBA8888);
        if (image.isNull()) {
            continue;
        }
        paths.append(it.value());
        remaining-=qint64(image.width())*image.height();
        const QImage clean(image.constBits(),image.width(),image.height(),image.bytesPerLine(),image.format());
        QBuffer png;
        png.open(QIODevice::WriteOnly);
        if (!clean.save(&png,"PNG")||bytes.size()+png.size()>limit) {
            return {{},{},"图文预览超过 12 MiB 或图片编码失败，请减少图片或仅发送正文。"};
        }
        header.append(QJsonArray{it.key(),int(png.size())});
        bytes+=png.data();
        thumbs.append(clean.scaled(100,70,Qt::KeepAspectRatio,Qt::SmoothTransformation).copy());
    }
    if (paths.isEmpty()) {
        return {{},{},"无法解码图片或超过 4000 万像素，请取消附带图片后发送正文。"};
    }
    const auto meta=QJsonDocument(header).toJson(QJsonDocument::Compact);
    if (meta.size()>131072||magic.size()+meta.size()+1+bytes.size()>limit) {
        return {{},{},"图文预览过大，请减少图片或仅发送正文。"};
    }
    return {magic+meta+'\n'+bytes,thumbs,{},paths};
}

// 接收端仅用原链接匹配内存图片，逐项检查长度和像素预算，不按链接访问磁盘。
inline bool unpack(const QByteArray &bytes,QString &text,QHash<QString,QImage> &images) {
    if (bytes.isEmpty()||bytes.size()>limit) {
        return false;
    }
    if (!bytes.startsWith(magic)) {
        if (bytes.size()>textLimit||!bytes.isValidUtf8()) {
            return false;
        }
        text=QString::fromUtf8(bytes);
        return true;
    }
    const auto end=bytes.indexOf('\n');
    if (end<=magic.size()||end-magic.size()>131072) {
        return false;
    }
    const auto header=QJsonDocument::fromJson(bytes.mid(magic.size(),end-magic.size())).array();
    const int length=header.at(0).toInt();
    if (header.size()<2||header.size()>maxPictures+1||length<1||length>textLimit||length>bytes.size()-end-1) {
        return false;
    }
    auto offset=end+1;
    const auto body=bytes.mid(offset,length);
    if (!body.isValidUtf8()) {
        return false;
    }
    offset+=length;
    qint64 remaining=maxPixels;
    QHash<QString,QImage> decoded;
    for (int i=1;i<header.size();++i) {
        const auto entry=header.at(i).toArray();
        const auto link=entry.at(0).toString();
        const int n=entry.at(1).toInt();
        if (link.isEmpty()||link.size()>2048||decoded.contains(link)||n<=0||n>bytes.size()-offset) {
            return false;
        }
        QBuffer data;
        data.setData(bytes.mid(offset,n));
        data.open(QIODevice::ReadOnly);
        QImageReader reader(&data,"png");
        reader.setAutoDetectImageFormat(false);
        const auto size=reader.size();
        const qint64 pixels=qint64(size.width())*size.height();
        if (size.isEmpty()||pixels>remaining) {
            return false;
        }
        remaining-=pixels;
        auto image=reader.read();
        if (image.isNull()||image.size()!=size) {
            return false;
        }
        decoded.insert(link,image.convertToFormat(QImage::Format_ARGB32));
        offset+=n;
    }
    if (offset!=bytes.size()) {
        return false;
    }
    images=std::move(decoded);
    text=QString::fromUtf8(body);
    return true;
}
}
