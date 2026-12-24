<div align="center">

[English](../../README.md) · [繁體中文](README.zh-TW.md) · **简体中文** · [日本語](README.ja.md) · [한국어](README.ko.md) · [Español](README.es.md) · [Français](README.fr.md) · [Deutsch](README.de.md) · [Português (Brasil)](README.pt-BR.md) · [Русский](README.ru.md)

# Desktop Simulator

**模拟 Windows 平板：触控、旋转、分辨率。无需 Visual Studio。**

<img src="../images/demo.gif" alt="Claude Code 在主机上操作模拟器，画面周围的光晕与标章表示 AI 正在操作" width="1100">

基于 Windows Child Session（子会话）重新实现 Visual Studio 2012/2013 附带的 Windows Simulator。<br>
原生 C++（Win32 + ATL），单一可执行文件。无 .NET，无 Electron，无 WebView。

[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](../../LICENSE)
![Platform](https://img.shields.io/badge/platform-Windows%2011-0078D4)
![Language](https://img.shields.io/badge/C%2B%2B-20-00599C)
![Runtime](https://img.shields.io/badge/runtime-static%20CRT%20%2B%20ATL-lightgrey)

</div>

---

## 模拟器

<div align="center">
<img src="../images/screenshot.jpg" alt="左：主机的 Windows 11。右：同一版本的 Windows 11 运行在 Desktop Simulator 内，套用 Windows 8 平板外框，工具栏位于右侧" width="1100">
</div>

### 功能

| 功能 | 说明 |
|---|---|
| **设备外框** | 无边框、圆角的 Windows 8 平板外观。边框上的实体 Windows 按钮会发送 Windows 键；在外框任意位置拖动即可移动窗口 |
| **单指触控** | 鼠标转为真实触控输入，通过 MS-RDPEI 传送。网页会收到 `pointerType: "touch"` 的 Pointer Events |
| **双指手势** | 捏合缩放与旋转，用画面上的两个圆点定位、鼠标滚轮操作。需要 AI 操控代理程序，未安装时会询问是否安装 |
| **边缘滑入** | 单指触控开启时，从外框拖进画面。任一触控模式开启时，外框不会拖动窗口 |
| **旋转** | 顺时针或逆时针 90°。窗口原地改变形状；Windows 按钮与前置摄像头移到对应的边 |
| **分辨率** | 与原版模拟器相同的九种预设，同时模拟物理尺寸与缩放比例 |
| **截图** | 将 PNG 存到桌面 |
| **置顶** | 外框与工具栏一并置顶 |
| **独立工具栏** | 停靠在外框旁的小窗口。点击时不会取得焦点，因此不会中断送往会话的键盘输入 |

### 运作方式

```mermaid
flowchart LR
    subgraph Host["主机 (DesktopSimulator.exe)"]
        Skin["设备外框<br/>MainWindow"]
        Tool["工具栏<br/>ToolbarWindow"]
        Touch["TouchController<br/>鼠标 → 触控注入"]
        Rdp["RdpHost<br/>MsRdpClient10 ActiveX"]
        Skin --- Tool
        Skin --> Rdp
        Touch --> Rdp
    end
    Rdp -- "ConnectToChildSession<br/>localhost, CredSSP" --> Child["Child Session<br/>完整的 Windows 桌面"]
    Touch -. "InjectTouchInput<br/>MS-RDPEI" .-> Child
```

- 画面来自 **Child Session**：Windows 内置的嵌套本地会话，与主机共用 Windows 安装、用户配置文件与文件系统。
- 触控通过 `InjectTouchInput` 注入应用自己的窗口，再由 RDP 控件经 MS-RDPEI 转送。触控本身不需要在会话内运行任何代理程序。
- 分辨率、物理尺寸、方向与缩放通过 `UpdateSessionDisplaySettings` 即时套用，无需重新连接。

### 使用方式

启动时应用会自动连接，正常情况下不会要求输入任何内容。只有 Windows 无法自行登录 Child Session 时（例如在登录 Windows 之后才启用 Child Session），才会弹出 Windows 自己的安全窗口，请在那里输入当前账户的密码。启用 Child Session 之后，注销 Windows 再重新登录，应该就不会再出现。DesktopSimulator 不会要求、读取或保存密码。

| 按钮 | 操作 |
|---|---|
| <img src="../images/icons/close.png" width="24" alt="close"> <img src="../images/icons/minimize.png" width="24" alt="minimize"> | 关闭、最小化 |
| <img src="../images/icons/topmost.png" width="24" alt="topmost"> | 置顶 |
| <img src="../images/icons/touch.png" width="24" alt="touch"> | 单指触控开/关 |
| <img src="../images/icons/pinch-zoom.png" width="24" alt="pinch-zoom"> | 捏合缩放开/关 |
| <img src="../images/icons/rotate-gesture.png" width="24" alt="rotate-gesture"> | 双指旋转开/关 |
| <img src="../images/icons/rotate-clockwise.png" width="24" alt="rotate-clockwise"> <img src="../images/icons/rotate-counterclockwise.png" width="24" alt="rotate-counterclockwise"> | 顺时针、逆时针旋转 |
| <img src="../images/icons/resolution.png" width="24" alt="resolution"> | 选择分辨率 |
| <img src="../images/icons/zoom.png" width="24" alt="zoom"> | 窗口缩放：适应屏幕、100%、75%、50% |
| <img src="../images/icons/screenshot.png" width="24" alt="screenshot"> | 截图到桌面 |
| <img src="../images/icons/ai-agent.png" width="24" alt="ai-agent"> | AI 操控设置 |
| <img src="../images/icons/pause-ai.png" width="24" alt="pause-ai"> | 暂停或恢复 AI 操控 |

- RDP 窗口取得焦点时，Windows 键与 `Alt+Tab` 会直接送入会话。
- **语言**依 Windows 设置的显示语言顺序，取第一个受支持的，都没有则使用英文。命令行加 `--lang=<标签>` 可强制指定：`en`、`zh-TW`、`zh-CN`、`ja`、`ko`、`es`、`fr`、`de`、`pt-BR`、`ru`。
- **Ctrl+Alt+T** 强制关闭触控模式。RDP 控件取得焦点时，按键会送入会话，因此这个脱离用热键由模拟器自行拦截。
- **Ctrl+Alt+P** 随时暂停或恢复 AI 操控，窗口最小化时也有效。
- 关闭窗口只会断开连接。Child Session 不会注销，其中的程序与状态会保留到下次连接。
- 在会话内注销会关闭模拟器。

## AI 操控

AI 工具在 Child Session 里工作：同一个账号的独立桌面，文件共用，打开的窗口与输入不共用。它在里面截图、点击、输入，不会碰到你自己的鼠标、键盘与窗口。

**这不是沙盒。** Child Session 是同一个 Windows 账户：文件、用户配置文件与网络都是共享的，只有桌面、窗口与输入是分开的。代理程序在 `127.0.0.1` 上以随机令牌监听，令牌只有你的账户读得到，但任何以你的账户运行的程序都能使用它。请把它当作任何一个你已登录的会话。[安全与安装细节](../security.md)（英文）。

- **隔离**：动作经由 Child Session 内的代理程序发出，不走主机的输入，AI 操作时你可以继续做自己的事。
- **看得见**：AI 操作时，画面周围会出现光晕与标有客户端名称的标章，停止约 2.5 秒后淡出，可在设置中关闭。
- **可随时叫停**：暂停按钮（或 Ctrl+Alt+P）让代理程序拒绝所有调用，并冻结 AI 启动的程序。设置窗口可结束这些程序或停止代理程序。[详情](../security.md)（英文）。
- **任何 MCP 客户端**：`sessionctl mcp` 是 MCP 服务器，并附 Claude、Codex、Gemini 通用的技能：[设置方式](../ai-setup.md)。

### 用 AI 工具设置

粘贴到 Claude Code、Codex CLI 或 Gemini CLI。AI 会自己下载并安装 DesktopSimulator，并用发行版的 SHA-256 检查下载内容。正常情况下不需要你动手，只有 Windows 要你输入密码时（见使用），它才会停下来请你操作。手动步骤：[设置方式](../ai-setup.md)。

**提示词做了什么：** 从 GitHub 下载发行版 zip，并用发行版附带的校验和验证 SHA-256；把 `DesktopSimulator.exe`、`sessionctl.exe`、`SessionAgent.exe` 复制到 `%LOCALAPPDATA%\DesktopSimulator\bin`；注册一个按用户的登录任务，只在 Child Session 内启动代理程序；在你的 AI 工具中注册名为 `desktop-simulator` 的 MCP 服务器。要移除：在 DesktopSimulator 的设置中点“移除”、删除该文件夹，并运行你的工具的 `mcp remove desktop-simulator`。

```text
Set up DesktopSimulator AI control. Follow https://raw.githubusercontent.com/zentring/DesktopSimulator/main/docs/ai-setup.md

1. Install or update DesktopSimulator yourself, even if it is already installed: download
   https://github.com/zentring/DesktopSimulator/releases/latest/download/DesktopSimulator-x64.zip and
   https://github.com/zentring/DesktopSimulator/releases/latest/download/DesktopSimulator-x64.zip.sha256, and check
   that the zip's SHA-256 equals the one in the .sha256 file. If it differs, or the .sha256 file is missing, stop and
   tell me. Then extract the zip to a temporary folder and run "DesktopSimulator.exe --install-ai" from there and
   wait for it to exit (it opens no window; exit code 0 means installed. In PowerShell pipe it to Out-String so it
   waits). It copies the simulator and its tools to %LOCALAPPDATA%\DesktopSimulator\bin, so the temporary folder is
   only needed until step 3.
2. Register it as an MCP server named desktop-simulator, using the command line of the tool you run in
   (claude mcp add / codex mcp add / gemini mcp add) with the full path to sessionctl.exe and the argument mcp.
3. If your tool supports skills, install or overwrite skills\desktop-simulator (from the extracted folder, or
   https://github.com/zentring/DesktopSimulator/tree/main/skills/desktop-simulator) into its user-level skills folder,
   then delete the temporary folder.
4. Verify with: sessionctl.exe start
   It opens DesktopSimulator if it is closed and waits for the agent. If it says I must do something (for example,
   a Windows Security window asking for my password), tell me and wait; do not retry in a loop.
5. Tell me to restart you so the MCP server loads.

Never log out of the Child Session unless I ask.
```

## 系统需求

- Windows 8.1 以上，包含家庭版；在 Windows 11 上开发，并在 Windows 8.1、10 上测试。在家庭版上，远程桌面设置页会显示不支持，但 Child Session 仍可使用
- 未禁用远程桌面连接（注册表值 `fDenyTSConnections` 为 0，即默认值）。不需要 RDP Wrapper 之类的工具
- 已启用 **Child Sessions**。应用在启动时检查前两项，并在窗口中说明缺少的项目
- 以账户密码登录的会话。PIN 登录是否可行仍在验证中；参见 [功能规格](../features.md)（繁体中文）的“原版的限制與本專案的改進”

<details>
<summary>检查并启用 Child Sessions</summary>

Microsoft 只记载了 API 途径，没有设置开关：[`WTSEnableChildSessions`](https://learn.microsoft.com/windows/win32/api/wtsapi32/nf-wtsapi32-wtsenablechildsessions) 用于启用，[`WTSIsChildSessionsEnabled`](https://learn.microsoft.com/windows/win32/api/wtsapi32/nf-wtsapi32-wtsischildsessionsenabled) 用于检查。

检查（标准权限）：

```powershell
Add-Type -Namespace Wts -Name Api -MemberDefinition '[DllImport("wtsapi32.dll", SetLastError=true)] public static extern bool WTSIsChildSessionsEnabled(out bool enabled);'
$enabled = $false
[void][Wts.Api]::WTSIsChildSessionsEnabled([ref]$enabled)
$enabled
```

启用后，需注销并重新登录。文档要求管理员权限；实测在 Windows 11 家庭版（build 26300）上，非提升权限的账户也能成功：

```powershell
Add-Type -Namespace Wts -Name Api -MemberDefinition '[DllImport("wtsapi32.dll", SetLastError=true)] public static extern bool WTSEnableChildSessions(bool enable);'
[Wts.Api]::WTSEnableChildSessions($true)
```

</details>

## 构建

需要安装含“使用 C++ 的桌面开发”工作负载与 ATL 的 Visual Studio。

```powershell
msbuild DesktopSimulator.sln /p:Configuration=Release /p:Platform=x64
```

输出为 `bin\x64\Release\DesktopSimulator.exe`。CRT 与 ATL 为静态链接，因此无需安装运行库。

## 已知限制

- **不支持双指手势**（缩放、旋转）。注入端与 RDP 输入窗口都收到两个接触点，但远程端只收到一个；原因在 `mstscax` 内部。调查过程与可能的方向见 [功能规格](../features.md) 的“雙指（捏合、旋轉）：擱置”一节（繁体中文）。
- **截图捕获的是显示出来的像素。** 窗口缩小时，图像会放大回会话分辨率，因此缩小时丢失的细节不会恢复。
- 会话的键盘布局不与本机设置同步。
- 未实现网络与位置模拟。

## 文档

[docs/features.md](../features.md)（繁体中文）涵盖与原版功能的对照、逆向工程与测试的发现（各标注为文档记载、实测或推断）、触控注入的取舍，以及路线图。

## 许可

[MIT](../../LICENSE) © 2026 Zentring LTD.

本项目与 Microsoft 无关。Windows 与 Visual Studio 为 Microsoft Corporation 的商标。

截图中的壁纸为《碧蓝档案》（Blue Archive）的同人作品。版权归原作者与权利人所有，不属于本项目的 MIT 许可范围。
