/**
 * Copyright (c) 2026 zaxen
 * @file CodeFence.h
 * @brief 源码、高亮和大纲共用的代码围栏识别
 * @author zaxen
 * @note 与原有高亮状态编码保持一致
 */
#pragma once
#include "Base.h"

namespace CodeFence {

// 正数的低位记录波浪号或反引号，其余位为围栏长度。
inline int opening(QStringView text) {
    text=text.trimmed();
    if (text.size()<3||(text.front()!=QChar(96)&&text.front()!='~')) {
        return 0;
    }
    int count=1;
    while (count<text.size()&&text.at(count)==text.front()) {
        ++count;
    }
    return count<3?0:count*2+int(text.front()=='~');
}

inline bool closing(QStringView text,int state) {
    text=text.trimmed();
    const auto symbol=state%2?QChar('~'):QChar(96);
    return state>0&&text.size()>=state/2&&
        std::all_of(text.begin(),text.end(),[symbol](QChar ch) { return ch==symbol; });
}

// 仅在源码模式下显式执行命令时调用，不在逐字输入路径扫描文档。
inline QPair<QTextBlock,QTextBlock> plainRange(const QTextBlock &target) {
    QTextBlock start;
    int state=0;
    for (auto row=target.document()->begin();row.isValid();row=row.next()) {
        const auto text=row.text();
        if (state) {
            if (closing(text,state)) {
                if (row.position()>=target.position()) {
                    return {start,row};
                }
                state=0;
                start=QTextBlock();
            }
        } else {
            state=opening(text);
            if (state) {
                start=row;
            } else if (row==target) {
                break;
            }
        }
    }
    return {start,QTextBlock()};
}
}
