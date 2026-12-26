#pragma once
#include "Base.h"

// 编辑器、工具栏和文档导出共用同一套行内规则。变量名中的下划线保留原样。
inline const QRegularExpression &inlineSyntax() {
    static const QRegularExpression pattern(R"rx(((?<!\x60)\x60++|\*{1,3}|(?<![a-zA-Z0-9_])_{1,3}|~~)([^\s].*?)\1|\[([^\]]+)\]\(([^)]+)\))rx");
    return pattern;
}

inline bool isStrong(const QString &marker) {
    return marker.size()>=2 && (marker.front()=='*'||marker.front()=='_');
}

inline bool isEmphasis(const QString &marker) {
    return (marker.size()==1||marker.size()==3)&&(marker.front()=='*'||marker.front()=='_');
}

inline QRegularExpressionMatch inlineAt(const QString &text,int start,int end) {
    if (text.size()>4096||end>text.size()) {
        return {};
    }
    auto matches=inlineSyntax().globalMatch(text);
    while (matches.hasNext()) {
        auto hit=matches.next();
        if (hit.capturedStart()>start) {
            break;
        }
        if (!hit.capturedLength(1)) {
            continue;
        }
        if ((start>=hit.capturedStart(2)&&end<=hit.capturedEnd(2))||
            (start==hit.capturedStart()&&end==hit.capturedEnd())) {
            return hit;
        }
    }
    return {};
}
