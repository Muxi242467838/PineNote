#pragma once
#include <QtGui/QImage>
#include <QtGui/QRegion>
#include <QtCore/QByteArray>
#include <QtCore/QString>
#include <QtCore/QHash>

// 构建时选择一份实现。界面与账号逻辑不包含系统 SDK 头文件。
namespace DesktopPlatform {
struct Defaults {
    QString textFont;
    QString codeFont;
    QString controlFont;
    QString accountScope;
    QHash<QString,QString> fontNames;
};
const Defaults &defaults();
QRegion clipWindow(quintptr handle,int radius,int thickness);
QImage decodePicture(const QString &path,qint64 budget);

// 每份数据目录独立。系统存储不可用时返回空或失败，不能降级为明文。
inline constexpr int sessionBytes=32;
QByteArray readSession(const QString &profile);
// 接管随机票据，失败须保留上次成功保存的内容。
bool saveSession(const QString &profile,QByteArray token);
bool removeSession(const QString &profile);
}
