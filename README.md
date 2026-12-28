# PineNote

**在同一页写 Markdown、看排版。** 在 Windows 上打开一个 EXE 就能离线写作。按 `Ctrl + S` 保存普通 UTF-8 文件，写完可复制成长图、打印成 PDF，或导出 DOCX 继续编辑。

[下载 PineNote 单文件预览版 · Windows x64](https://github.com/Muxi242467838/PineNote/releases/download/qt-preview-2026.12.28.2/PineNote.exe) · [版本说明与 SHA-256](https://github.com/Muxi242467838/PineNote/releases/tag/qt-preview-2026.12.28.2) · [稳定版 v1.1.1](#下载-v111) · [English](README_EN.md)

<a href="https://github.com/Muxi242467838/PineNote/releases/download/qt-preview-2026.12.27/PineNote-Intro.mp4">
  <picture>
    <source media="(prefers-reduced-motion: reduce)" srcset="docs/ui/poster.png">
    <img src="docs/ui/preview.webp" alt="PineNote 功能短片《松林读书会》，从写下第一行到导出和分享，点击下载 40 秒有声版" width="100%">
  </picture>
</a>

[下载《松林读书会》有声短片 · 40 秒 / 1080p / 可选英文字幕](https://github.com/Muxi242467838/PineNote/releases/download/qt-preview-2026.12.27/PineNote-Intro.mp4) · [浏览 PineNote 源码](PineNote) · [构建与重新链接](PineNote/BUILD.md)

## PineNote 预览版 · 2026-12-28

光标移到文字上，Markdown 标记随之展开。移开光标，正文、任务清单和代码块回到阅读排版。像素工具栏会显示当前的标题级别和格式状态。

![松林读书会笔记，选中“听风”后加粗按钮保持高亮](docs/ui/writing.png)

试试短片里的[《松林读书会》示例笔记](docs/examples/reading-club.md)。在 PineNote 中打开文件，选中「听风」，点一下 **B** 取消加粗，再点一下恢复。

### 写作与分享

| 想做什么 | 怎么用 |
| --- | --- |
| 写技术笔记 | 展开标题按钮旁的箭头选择 H1–H6。加粗、斜体和行内代码按钮会显示选区的格式，再点一次取消。点击代码块上方的语言标签即可修改。 |
| 整理长文 | 用可折叠大纲跳转章节，或在本地文件面板按名称搜索。后台读取文件时可按 Esc 取消，大文件可自动使用轻量源码模式。 |
| 调整阅读节奏 | 在「字体与排版」搜索本机字体，为正文、标题和代码分别选字体。H1–H6 可独立调字号，预览会跟随当前设置。 |
| 直接粘贴到聊天软件 | 打开「设置 → 主题与编辑 → 长图仅复制到剪贴板」。长图支持 PNG、JPG，按排版高度限制为 16,000 像素。 |
| 打印或继续编辑 | 导出分页 A4 PDF，或用 DOCX 保留可编辑的文字、标题和表格，包含文档内的本地图片。 |

**试试键盘操作**　按 `Ctrl+1` 到 `Ctrl+6` 设置标题，`Ctrl+0` 恢复正文，`Ctrl+Shift+K` 插入代码块，`Ctrl+T` 插入表格。表格内按 `Tab` 和 `Shift+Tab` 换格，`Ctrl+Enter` 在下方增行。按 `F1` 可搜索或修改 31 个命令的键位，重复设置会立即提示。

大文件源码模式先排首屏，输入时只重新排版受影响的段落。正文与源码视图切换时保留阅读位置。查看[这次更新的完整说明](CHANGELOG.md)。

<details>
<summary>浏览雾蓝和暮色界面、排版设置与快捷键</summary>

[打开雾蓝编辑器原图](docs/ui/editor.png)

| 雾蓝与七套配色 | 暮色主题预览 |
| --- | --- |
| ![主题与编辑选项](docs/ui/settings.png) | ![深色设置页](docs/ui/dark.png) |
| **字体、字号与行距** | **暮色编辑器** |
| ![字体和排版](docs/ui/type.png) | ![暮色代码块](docs/ui/night.png) |
| **键位分组与搜索** | **窄屏冲突提示** |
| ![快捷键页](docs/ui/shortcuts.png) | ![窄窗口标出冲突的标题快捷键](docs/ui/key-warning.png) |

</details>

### 同网好友与写作成就

点击工具栏的纸飞机，把当前笔记作为只读快照发给好友。勾选「附带图片」后可以核对缩略图，聊天卡片会显示邀请是否送达。好友打开快照时双方需要在线。修改或清空个性签名后，已添加的局域网好友也能看到变化。

双方使用同一版 PineNote 客户端，登录后开启自动发现。同一局域网允许组播时，无需手填 IP。通过昵称找到对方，核对身份短码，再发送好友申请。确认后可以聊天、查看好友等级、翻阅历史记录。对方离线时，待发消息会在双方再次同时在线后重试。

每手动输入一个非空白字符获得 1 XP，粘贴不计入。每 1,000 XP 升一级，最高 9,999 级。14 项成就涵盖创作里程碑、首次添加好友和首次聊天。升级和解锁成就时会落下像素星星。

| 最近会话与经验条 | 成就收藏 |
| --- | --- |
| ![打开消息侧栏的编辑器](docs/ui/studio.png) | ![像素经验条与成就卡片](docs/ui/achievements.png) |
| **好友与账号** | **聊天与消息状态** |
| ![本机好友和好友等级](docs/ui/friends.png) | ![聊天气泡和像素头像](docs/ui/chat.png) |

<details>
<summary>查看好友申请和资料卡</summary>

| 核对好友申请 | 好友资料 |
| --- | --- |
| ![同意或拒绝申请](docs/ui/request.png) | ![好友签名和等级](docs/ui/profile.png) |

</details>

截图和短片使用演示笔记、账号与消息。片中的松林和浮岛是演示动画。

### 试用前须知

- PineNote 预览版采用 C++ 和静态 Qt，运行时无需另装 Node.js 或 .NET。预览版未签名，请把 EXE 放到新目录，先用笔记副本试用。
- 原版账号可在本机只读核验并带入写作进度。旧版好友和聊天记录不会自动迁移。仍需连接原版共享服务时，请使用下方稳定版。
- 开启同网发现后，设备会在局域网内广播昵称与身份公钥。可在「设置 → 好友与账号」关闭。建议在可信网络中使用。删除好友会停止发送待发消息，已保存的聊天记录仍留在本机。
- 已做同一台电脑上的双端回环测试，跨设备发现还取决于网络是否允许组播。

## 稳定版 · Windows Forms

用普通 UTF-8 文件写笔记。编辑区会在光标附近展开 Markdown 标记，支持大纲、任务列表、表格和本地图片。离线写作无需账号。可选的好友和文字聊天服务适合可信小组。

## 下载 v1.1.1

| 文件 | 怎么选 |
| --- | --- |
| [PineNote.exe](https://github.com/Muxi242467838/PineNote/releases/latest/download/PineNote.exe) | 可离线编辑、导出文档或连接现有共享服务 |
| [Windows 便携包](https://github.com/Muxi242467838/PineNote/releases/latest/download/PineNote-Windows-x64.zip) | EXE、本机账号脚本、说明和许可证。启用本机账号需 Node.js 26 |
| [局域网服务端](https://github.com/Muxi242467838/PineNote/releases/latest/download/PineNote-Server.zip) | 主机用的脚本包，依赖 Node.js 26 和 PowerShell 7 |
| [完整源码 ZIP](https://github.com/Muxi242467838/PineNote/archive/refs/tags/v1.1.1.zip) | 开发者下载，包含客户端、服务端、构建脚本和测试 |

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

- [PineNote 客户端](PineNote) · [WinForms 客户端](src/Client) · [服务端](src/Server) · [测试](tests) · [更新记录](CHANGELOG.md)
- [贡献指南](CONTRIBUTING.md) · [安全说明](SECURITY.md) · [参考项目及版权说明](NOTICE.md)

[MIT 许可](LICENSE) · Copyright © 2026 zaxen. 本项目是独立软件，与 PINE64 的同名硬件无关联。
