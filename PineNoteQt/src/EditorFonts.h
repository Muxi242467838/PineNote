#pragma once
#include "Base.h"

// 空值表示使用本机默认字体。标题未指定时跟随正文。
struct EditorFonts {
    QString body;
    QString title;
    QString code;

    bool operator!=(const EditorFonts &other) const {
        return body!=other.body||title!=other.title||code!=other.code;
    }

    static QString available(const QString &name,bool fixed=false) {
        if (name.isEmpty()||name.size()>128||name.startsWith('@')||!QFontDatabase::hasFamily(name)||
            QFontDatabase::isPrivateFamily(name)||(fixed&&!QFontDatabase::isFixedPitch(name))) {
            return {};
        }
        return name;
    }
    static EditorFonts fromJson(const QJsonObject &obj) {
        return {available(obj.value("body").toString()),available(obj.value("title").toString()),
                available(obj.value("code").toString(),true)};
    }
    QJsonObject toJson() const {
        return {{"body",body},{"title",title},{"code",code}};
    }
    QStringList families(bool isCode=false,bool isTitle=false) const {
        const auto &platform=DesktopPlatform::defaults();
        QStringList result;
        if (isCode) {
            result.append(code.isEmpty()?platform.codeFont:code);
        } else if (isTitle&&!title.isEmpty()) {
            result.append(title);
        }
        if (!body.isEmpty()&&!result.contains(body)) {
            result.append(body);
        }
        if (!result.contains(platform.textFont)) {
            result.append(platform.textFont);
        }
        return result;
    }
    QFont font(int size,bool isCode=false,bool isTitle=false) const {
        QFont result;
        result.setFamilies(families(isCode,isTitle));
        result.setPointSize(size);
        return smoothFont(result);
    }
};
