# PineNote

Windows 原生 Markdown 编辑器 · x64 · MIT · [English](README_EN.md)

用普通 UTF-8 文件写笔记。编辑区会在光标附近展开 Markdown 标记，支持大纲、任务列表、表格和本地图片。离线写作无需账号。可选的好友和文字聊天服务适合可信小组。

## 下载 v1.1.0

| 文件 | 怎么选 |
| --- | --- |
| [PineNote.exe](https://github.com/Muxi242467838/PineNote/releases/latest/download/PineNote.exe) | 可离线编辑、导出文档或连接现有共享服务 |
| [Windows 便携包](https://github.com/Muxi242467838/PineNote/releases/latest/download/PineNote-Windows-x64.zip) | EXE、本机账号脚本、说明和许可证。启用本机账号需 Node.js 26 |
| [局域网服务端](https://github.com/Muxi242467838/PineNote/releases/latest/download/PineNote-Server.zip) | 主机用的脚本包，依赖 Node.js 26 和 PowerShell 7 |
| [完整源码 ZIP](https://github.com/Muxi242467838/PineNote/archive/refs/tags/v1.1.0.zip) | 开发者下载，包含客户端、服务端、构建脚本和测试 |

[全部版本和 SHA256SUMS.txt](https://github.com/Muxi242467838/PineNote/releases) · [使用说明](docs/Guide.md) · [局域网配置](docs/Network.md) · [从源码构建](docs/Build.md)

需要 Windows x64 和 .NET Framework 4.8。发行包暂未进行代码签名。请从本仓库下载并核对哈希。转发单文件程序时请附上 [MIT 许可证](LICENSE)。

## 使用

左侧切换文件夹、大纲、好友和消息，右侧保留编辑区。左下角齿轮可选择七套配色、对称边距、快捷键和大文件模式。

- **编辑**。折叠大纲，编辑代码块语言，按主题显示语法颜色。打开长文时可先看预览。
- **导出**。用图片按钮生成 PNG、JPEG 或复制长图，用文档按钮生成 A4 图像型 PDF 或可编辑的 DOCX。
- **成长**。登录后在底部等级条查看写作与社交成就。好友能看到等级。更新本机账号功能时，请同时替换便携包中的 `Accounts.cjs`。共享账号需要主机更新服务端。

![PineNote 设置窗口](assets/settings.png)

本版本不提供云端账号、备份或公网服务。聊天记录保存在主机上，没有端到端加密。复杂嵌套语法、在线图片与数学公式尚未完整支持。

## 项目与许可

- [客户端](src/Client) · [服务端](src/Server) · [测试](tests) · [更新记录](CHANGELOG.md)
- [贡献指南](CONTRIBUTING.md) · [安全说明](SECURITY.md) · [参考项目及版权说明](NOTICE.md)

Copyright © 2026 zaxen. 本项目是独立软件，与 PINE64 的同名硬件无关联。
