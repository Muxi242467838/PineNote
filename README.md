# PineNote

**在同一页写 Markdown、看排版。** 在 Windows 上打开一个 EXE 就能离线写作。按 `Ctrl + S` 保存普通 UTF-8 文件，写完可复制成长图、打印成 PDF，或导出 DOCX 继续编辑。

[下载 PineNote 单文件预览版 · Windows x64](https://github.com/Muxi242467838/PineNote/releases/download/preview-2026.12.28.3/PineNote.exe) · [版本说明与 SHA-256](https://github.com/Muxi242467838/PineNote/releases/tag/preview-2026.12.28.3) · [English](README_EN.md)

<a href="https://github.com/Muxi242467838/PineNote/releases/download/preview-2026.12.27/PineNote-Intro.mp4">
  <picture>
    <source media="(prefers-reduced-motion: reduce)" srcset="docs/ui/poster.png">
    <img src="docs/ui/preview.webp" alt="PineNote 功能短片《松林读书会》，从写下第一行到导出和分享，点击下载 40 秒有声版" width="100%">
  </picture>
</a>

[下载《松林读书会》有声短片 · 40 秒 / 1080p / 可选英文字幕](https://github.com/Muxi242467838/PineNote/releases/download/preview-2026.12.27/PineNote-Intro.mp4) · [浏览 PineNote 源码](PineNote) · [构建与重新链接](PineNote/BUILD.md)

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

好友列表按昵称排序，等级旁可查看签名。最近会话按消息时间排序，显示消息摘要和未读数。点击「发起聊天」可直接搜索好友。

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
- 原版账号可在本机只读核验并带入写作进度。旧版好友和聊天记录不会自动迁移。
- 开启同网发现后，设备会在局域网内广播昵称与身份公钥。可在「设置 → 好友与账号」关闭。建议在可信网络中使用。删除好友会停止发送待发消息，已保存的聊天记录仍留在本机。
- 已做同一台电脑上的双端回环测试，跨设备发现还取决于网络是否允许组播。

## 项目与许可

[使用指南](docs/Guide.md) · [源码](PineNote) · [测试](PineNote/tests) · [更新记录](CHANGELOG.md) · [贡献指南](CONTRIBUTING.md) · [安全说明](SECURITY.md) · [参考与致谢](NOTICE.md)

[MIT 许可](LICENSE) · Copyright © 2026 zaxen. 本项目是独立软件，与 PINE64 的同名硬件无关联。
