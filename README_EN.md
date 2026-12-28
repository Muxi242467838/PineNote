# PineNote

**Local Markdown, ready to share.** Open a single Windows executable and write offline in ordinary UTF-8 files. Save with `Ctrl + S`, copy a long image into chat, print a PDF or keep editing a DOCX. The interface is in Chinese.

[Download PineNote preview · Windows x64](https://github.com/Muxi242467838/PineNote/releases/download/qt-preview-2026.12.28.2/PineNote.exe) · [Release notes and SHA-256](https://github.com/Muxi242467838/PineNote/releases/tag/qt-preview-2026.12.28.2) · [Stable v1.1.1](#stable-winforms-client) · [中文](README.md)

<a href="https://github.com/Muxi242467838/PineNote/releases/download/qt-preview-2026.12.27/PineNote-Intro.mp4">
  <picture>
    <source media="(prefers-reduced-motion: reduce)" srcset="docs/ui/poster.png">
    <img src="docs/ui/preview.webp" alt="PineNote in 40 seconds. Click to download the 1080p film with music." width="100%">
  </picture>
</a>

[Download the 40-second film with music · 1080p · optional English subtitles](https://github.com/Muxi242467838/PineNote/releases/download/qt-preview-2026.12.27/PineNote-Intro.mp4) · [PineNote client](PineNote) · [Build and relink](PineNote/BUILD.md)

## PineNote preview · 2026-12-28

Move the cursor into a passage to reveal its Markdown markers. Move away to read formatted paragraphs, tasks and code. The pixel toolbar tracks the heading level and highlights active formatting. Press bold, italic or inline code again to turn it off.

![The Pine Reading Club note with a selection and the bold button active](docs/ui/writing.png)

Open the [example note](docs/examples/reading-club.md) in PineNote, select **听风**, then click **B** twice to toggle bold off and on.

### Write and share

- Jump through a collapsible outline or search local files. Press Esc to cancel a background file load. Large notes can open in source mode.
- Search installed fonts by Chinese or English name. Choose separate fonts for body text, headings and code, adjust H1–H6 sizes independently and preview changes as you type.
- Copy a rendered note directly to the clipboard or export PNG, JPEG, paginated A4 PDF or editable DOCX. Long images are limited to 16,000 rendered pixels in height.

**Try the keyboard.** Use `Ctrl+1` through `Ctrl+6` for headings, `Ctrl+0` for body text, `Ctrl+Shift+K` for a code block and `Ctrl+T` for a table. In a table, move with `Tab` or `Shift+Tab` and add a row with `Ctrl+Enter`. Press `F1` to search and remap 31 commands. Conflicts appear as you edit.

Large notes in source mode render the first screen first. Editing a line only reflows the affected paragraphs. Switching views keeps your reading position.

<details>
<summary>See the theme picker, font settings and night mode</summary>

[Open the full editor screenshot](docs/ui/editor.png)

| Theme picker | Dark preview |
| --- | --- |
| ![Seven color schemes](docs/ui/settings.png) | ![Dark settings](docs/ui/dark.png) |
| **Typography** | **Night editor** |
| ![Heading, body and code sizes](docs/ui/type.png) | ![Dark syntax colors](docs/ui/night.png) |
| **Shortcut search** | **Conflicts on smaller screens** |
| ![Keyboard shortcuts](docs/ui/shortcuts.png) | ![Conflicting heading shortcuts in a narrow window](docs/ui/key-warning.png) |

</details>

### Nearby friends and writing progress

Click the paper plane to share a read-only snapshot of your note. Review optional images before sending and check invitation delivery in chat. Both devices must be online to open a snapshot. Profile updates, including clearing your bio, sync with confirmed LAN friends.

Sign in on both devices with matching PineNote builds. Enable discovery on a trusted LAN that allows multicast. Verify the short code before accepting a request. Messages queued while a friend is offline retry when both devices are available. Removing a friend stops pending sends and retains local chat history.

Earn one XP per typed non-whitespace character, excluding paste. Level up every 1,000 XP to a maximum of 9,999. See friends’ levels and collect 14 achievements for writing and social milestones.

| Conversations and XP | Achievements |
| --- | --- |
| ![Message sidebar](docs/ui/studio.png) | ![Writing progress](docs/ui/achievements.png) |
| **Friends** | **Chat** |
| ![Local contacts and friend levels](docs/ui/friends.png) | ![Messages and pixel avatars](docs/ui/chat.png) |

<details>
<summary>Requests and profiles</summary>

| Requests | Profile |
| --- | --- |
| ![Review a request](docs/ui/request.png) | ![Friend profile](docs/ui/profile.png) |

</details>

### Before trying the preview

The client uses static Qt and runs without a separate Qt, .NET or Node.js installation. The download is unsigned. The screenshots and film use sample data. The forest and floating island are illustrations for the film.

We tested discovery with two peers on one PC. While discovery is on, your LAN peers can see your nickname and public key. Turn it off in account settings. The preview can verify a local legacy account read-only and import writing progress. Contacts, chats and the shared service remain separate from the legacy version. Keep it in a separate directory and try it with copies of your notes first.

## Stable WinForms client

[Download EXE](https://github.com/Muxi242467838/PineNote/releases/latest/download/PineNote.exe) · [All packages](https://github.com/Muxi242467838/PineNote/releases/latest) · [Source ZIP](https://github.com/Muxi242467838/PineNote/archive/refs/tags/v1.1.1.zip)

Open UTF-8 notes locally without signing in. The native WinForms client supports outlines, task lists, tables, local images and seven themes. The interface is in Chinese. Complex syntax and math rendering are limited. Save changes manually.

Export PNG or JPEG images up to 16,000 pixels tall, copy an image directly to the clipboard, or create a paginated image-based PDF or editable DOCX. The Word export supports common Markdown elements and uses document styles independent of the editor theme.

Signed-in users can earn levels and achievements. Friends see your level. The account service receives input counts for progress tracking, not note contents. Update the local account script or LAN server along with the client to enable these features.

Requires .NET Framework 4.8. The unsigned EXE works offline. The portable archive adds an optional local account script requiring Node.js 26. The LAN server also needs PowerShell 7. Only use trusted private networks. The host can read chat history.

Build in PowerShell 7 with the command in [Build](docs/Build.md). See [MIT](LICENSE) and [credits](NOTICE.md).

PineNote is an independent software project with no connection to the PINE64 device of the same name.
