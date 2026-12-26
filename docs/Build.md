# 从源码构建

Windows x64，.NET Framework 4.8，PowerShell 7.2 或更高版本。打包和账号测试还需要 Node.js 26 x64。先解压源码，进入仓库根目录。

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

编译器需要 .NET Framework 自带的 System.IO.Compression，文档导出无需安装 Office。完整桌面测试会检查导出样例、账号切换、成长进度及侧栏布局，生成的临时文件保存在 work 和 artifacts 中。

只测编辑器性能时，运行下面的命令。测试使用合成笔记，分别记录正文、代码、表格和轻量源码的打开与编辑耗时，并检查撤销记录的文本量。打开时间取三次的中位数，单次编辑包含插入、记录及排版，不含输入防抖等待时间。建议在相同电脑、显示缩放和负载下重复对比。

```powershell
& 'C:\Program Files\PowerShell\7\pwsh.exe' -NoProfile -File .\scripts\test.ps1 -Benchmark
```

发布前同步更新 Version.cs、PineNote.manifest、下载链接和变更记录。推送与产品版本对应的 v 标签即可触发自动发布。常规提交只编译和测试。
