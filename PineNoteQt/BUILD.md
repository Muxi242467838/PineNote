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

验收构建运行临时账号、编辑、局域网回环与导出检查，生成示例截图和文档。发布前必须执行第二次普通构建，取 build-static\PineNote.exe。使用 dumpbin /dependents 检查系统依赖。应用运行无需另装 Qt、.NET 或 Node.js。

## 第三方组件

PineNote 应用代码沿用仓库 MIT 许可。静态链接的 Qt Base 6.9.1 使用 GNU LGPL v3，允许替换、修改该库及为调试修改而进行逆向工程。见 [LGPL v3](licenses/LGPL-3.0-only.txt) 和 [GPL v3](licenses/GPL-3.0-only.txt)。Qt 自带组件许可与来源见 [构建清单](licenses/qtbase-6.9.1.spdx)、licenses 目录及相应 Qt 源码中的 qt_attribution.json 和 LICENSE 文件。libsodium 使用 [ISC 许可](licenses/libsodium-ISC.txt)。发布静态版本时请一并提供对应的 Qt 源码、应用源码、构建说明及许可证。
