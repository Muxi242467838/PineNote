# 从源码构建

Windows x64，.NET Framework 4.8，PowerShell 7。先解压源码，进入仓库根目录。

```powershell
& 'C:\Program Files\PowerShell\7\pwsh.exe' -NoProfile -File .\scripts\build.ps1
& 'C:\Program Files\PowerShell\7\pwsh.exe' -NoProfile -File .\scripts\package.ps1
```

产物位于 artifacts。脚本使用系统 .NET Framework 64 位 C# 编译器。也可用安装了 .NET 桌面开发工作负载和 .NET Framework 4.8 目标包的 Visual Studio 打开 PineNote.sln。

使用默认路径安装 Node.js 26 x64 后可运行测试。窗口测试需要交互式桌面，使用临时测试库。

```powershell
node --test tests/server.test.cjs
& 'C:\Program Files\PowerShell\7\pwsh.exe' -NoProfile -File .\scripts\test.ps1
```

维护者更新 Version.cs 和变更记录后，推送与产品版本对应的 v 标签即可触发自动发布。常规提交只编译和测试。
