# PineNote Qt · Windows x64

本目录为独立的 C++17 客户端。使用 Visual Studio 2022 Community 的“使用 C++ 的桌面开发”工作负载、MSVC v143 x64、Windows SDK、CMake 3.22 或以上、Ninja 和 PowerShell 7。其他 VS 版本请调整 build.ps1 中的安装目录。以下操作从本目录下的 x64 Native Tools 命令提示符执行。

## 准备依赖

| 依赖 | 下载与校验（SHA-256） |
| --- | --- |
| [Qt Base 6.9.1 源码](https://download.qt.io/archive/qt/6.9/6.9.1/submodules/qtbase-everywhere-src-6.9.1.zip) | EFA6D8EF9F7AE0FD9F7D280FBFF574D71882B60A357AE639E516DC173CF26986 |
| [libsodium 1.0.20 MSVC](https://download.libsodium.org/libsodium/releases/libsodium-1.0.20-msvc.zip) | 2FF97F9E3F5B341BDC808E698057BEA1AE454F99E29FF6F9B62E14D0EB1B1BAA |

把源码解压到 toolchain\qtbase-everywhere-src-6.9.1。将 libsodium 的 include 和 x64 目录放在 toolchain\libsodium 下。使用 x64\Release\v143\static\libsodium.lib。

## 静态构建和重新链接

阅读并接受适用的开源条款后配置 Qt。要链接自行修改的 Qt，可替换源码，在全新的构建目录执行相同命令。请保留与 Qt 一致的私有头文件，DOCX 打包需要 CorePrivate，编辑区的显示行距需要 GuiPrivate。

```bat
mkdir toolchain\obj
cd toolchain\obj
call ..\qtbase-everywhere-src-6.9.1\configure.bat -prefix "%CD%\..\static" -static -static-runtime -opensource -confirm-license -release -nomake examples -nomake tests -no-opengl -no-feature-vulkan -no-feature-dbus -schannel -qt-sqlite -no-icu -no-openssl
cmake --build . --parallel 4
cmake --install .
cd ..\..
"C:\Program Files\PowerShell\7\pwsh.exe" -NoProfile -File .\build.ps1 -Check
"C:\Program Files\PowerShell\7\pwsh.exe" -NoProfile -File .\build.ps1
```

验收构建在 `build-static/Testing` 下运行临时账号、编辑、局域网回环与导出检查，生成示例截图、文档和 `ui-timing.log`。它不会替换日常使用的主程序。发布前必须执行第二次普通构建，取 build-static\PineNote.exe。使用 dumpbin /dependents 检查系统依赖。应用运行无需另装 Qt、.NET 或 Node.js。

## 编辑器回归检查

- `tests/SourceChecks.h` 对照 Qt 默认排版，检查换行、光标命中、跨段选择、撤销、窗口缩放、输入法事件和跳到文末。大文件源码视图从 1,200 个段落开始使用 `SourceLayout`，先排首屏，再分批补齐其余段落。格式化阅读、打印和长图继续使用 Qt 默认排版。
- `tests/EditingChecks.h` 和 `tests/CompositionChecks.h` 覆盖代码空行、首字输入、预编辑和撤销。空行字形和行距的 Qt 私有接口集中在 `src/DisplaySpacing.h`，切换排版时还使用 Qt 自带的 `QTextDocumentLayout`。升级 Qt 时请重新核对这些接口。
- `tests/TypographyChecks.h` 检查字体搜索、排版预览、窄窗口、快捷键录制及冲突提示。界面样本和计时使用合成数据，`ui-timing.log` 记录本机预热后的中位耗时，供相同机器及缩放下比较。模拟输入事件无法覆盖所有实体输入法和候选窗。

## 平台接口

目前只构建 Windows x64。编辑器、导出、账号、数据库和局域网协议共用一份源码。

- `src/DesktopPlatform.h` 定义界面字体、账号提示和当前系统用户的会话存储接口。`src/WindowsPlatform.cpp` 是唯一实现。Windows 继续使用 DPAPI 和原有的 `session.dat`。数据库只存票据摘要，平台存储失败时保留上一份有效记录。
- `cmake/Windows.cmake` 选择实现文件、编译参数、资源、系统库和静态插件。新增平台时在顶层 CMake 选择对应文件，实现同一接口并提供会话兼容性测试。无需复制编辑器或账号模块。
- 快捷键以 Qt 的可移植格式保存，界面使用系统显示格式。DOCX 的字体名称属于文档内容，独立于界面默认字体。

## 第三方组件

PineNote 应用代码沿用仓库 MIT 许可。静态链接的 Qt Base 6.9.1 使用 GNU LGPL v3，允许替换、修改该库及为调试修改而进行逆向工程。见 [LGPL v3](licenses/LGPL-3.0-only.txt) 和 [GPL v3](licenses/GPL-3.0-only.txt)。Qt 自带组件许可与来源见 [构建清单](licenses/qtbase-6.9.1.spdx)、licenses 目录及相应 Qt 源码中的 qt_attribution.json 和 LICENSE 文件。libsodium 使用 [ISC 许可](licenses/libsodium-ISC.txt)。发布静态版本时请一并提供对应的 Qt 源码、应用源码、构建说明及许可证。
