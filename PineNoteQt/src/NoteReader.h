#pragma once
#include "Base.h"

struct NoteReadResult {
    QByteArray bytes;
    QString text;
    QString error;
    bool large=false;
    bool crlf=false;

    static NoteReadResult decode(QByteArray data) {
        NoteReadResult result;
        if (data.contains('\0')||!data.isValidUtf8()) {
            result.error="文件不是有效的 UTF-8 文本。原笔记未更改。";
            return result;
        }
        result.crlf=data.contains("\r\n");
        result.text=QString::fromUtf8(data);
        result.large=result.text.size()>60000||result.text.count('\n')>=1200;
        result.bytes=std::move(data);
        return result;
    }
};

// 后台任务不持有窗口或编辑器，切换到另一篇笔记后即可安全地放弃旧结果。
inline void readNote(QPromise<NoteReadResult> &task,const QString &path) {
    if (task.isCanceled()) {
        return;
    }
    auto fail=[&task](const QString &message) {
        NoteReadResult result;
        result.error=message;
        task.addResult(std::move(result));
    };
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        fail(file.errorString());
        return;
    }
    const auto size=file.size();
    if (size<0||size>=std::numeric_limits<int>::max()) {
        fail("文件超出编辑器可寻址的范围。");
        return;
    }
    QByteArray bytes;
    bytes.reserve(qMin(size,qint64(8*1024*1024)));
    task.setProgressRange(0,100);
    while (!task.isCanceled()) {
        const auto part=file.read(256*1024);
        if (file.error()!=QFileDevice::NoError) {
            fail(file.errorString());
            return;
        }
        if (part.isEmpty()) {
            break;
        }
        if (bytes.size()+part.size()>size) {
            fail("读取时文件发生变化，请重新打开。");
            return;
        }
        bytes.append(part);
        task.setProgressValue(int(bytes.size()*90/qMax(qint64(1),size)));
    }
    if (task.isCanceled()) {
        return;
    }
    if (bytes.size()!=size) {
        fail("未能读取完整文件，请重新打开。");
        return;
    }
    file.close();
    task.addResult(NoteReadResult::decode(std::move(bytes)));
}
