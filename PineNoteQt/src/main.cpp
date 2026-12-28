// Copyright (c) 2026 zaxen
// 启动原生笔记窗口。
#include "Window.h"
#ifdef PINE_CHECK
#include "../tests/Editor.h"
#endif

int main(int _nArgc,char **_ppArgv)
{
    QApplication objApp(_nArgc,_ppArgv);
    QCoreApplication::setApplicationName("PineNoteQt");
    QApplication::setStyle("Fusion");
    QApplication::setFont(smoothFont(QApplication::font()));
#ifdef PINE_CHECK
    // 测试窗口构造时就会加载配置，必须先隔离数据目录。
    QTemporaryDir objConfig;
    if (!objConfig.isValid())
    {
        return 30;
    }
    qputenv("PINE_QT_DATA",objConfig.path().toUtf8());
#endif
    Window objWindow;
#ifdef PINE_CHECK
    return CheckEditor(objWindow);
#else
    // 从资源管理器启动时区分笔记和文件夹。
    const auto c_lstArgs=objApp.arguments();
    if (c_lstArgs.size()>1)
    {
        objWindow.openPath(c_lstArgs[1]);
    }
    objWindow.show();
    return objApp.exec();
#endif
}
