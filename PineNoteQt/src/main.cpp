/**
 * Copyright (c) 2026 zaxen
 * @file main.cpp
 * @brief 启动原生笔记窗口
 * @author zaxen
 * @date 2026-12-26
 * @version 开发中
 * @note 启动原生笔记窗口
 */
#include "Window.h" // 引入"Window.h"接口
#ifdef PINE_CHECK // 仅测试构建包含验收用例
#include "../tests/Editor.h" // 引入"../tests/Editor.h"接口
#endif // 测试用例

/**
 * @brief 启动原生 PineNote
 * @param [IN] _nArgc 参数数量
 * @param [IN] _ppArgv 参数列表
 * @return 程序退出码
 * @note 启动原生 PineNote
 */
int main(int _nArgc,char **_ppArgv)
{ // 开始处理
    QApplication objApp(_nArgc,_ppArgv); ///< 由 Qt 管理消息循环
    QCoreApplication::setApplicationName("PineNoteQt"); ///< 独立数据目录
    QApplication::setStyle("Fusion"); ///< 稳定跨主题外观
#ifdef PINE_CHECK // 测试独立目录
    QTemporaryDir objConfig; ///< 测试结束自动销毁
    if (!objConfig.isValid()) ///< 防止覆盖用户设置
    { // 开始处理
        return 30; ///< 临时目录不可用
    } // 结束当前作用域
    qputenv("PINE_QT_DATA",objConfig.path().toUtf8()); ///< 设置隔离位置
#endif // 用户配置保护
    Window objWindow; ///< 主窗口由栈管理
#ifdef PINE_CHECK // 隔离验收
    return CheckEditor(objWindow); ///< 无需访问用户资料
#else // 正常启动
    const auto c_lstArgs=objApp.arguments(); ///< 支持 Unicode 文件名
    if (c_lstArgs.size()>1) ///< 拖放或命令行启动
    { // 开始处理
        objWindow.Open(QFileInfo(c_lstArgs[1]).absoluteFilePath()); ///< 明确打开的文件
    } // 结束当前作用域
    objWindow.show(); ///< 展示编辑器
    return objApp.exec(); ///< 运行事件循环
#endif // 结束构建分支
} // 结束当前作用域
