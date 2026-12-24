<div align="center">

**English** · [繁體中文](docs/readme/README.zh-TW.md) · [简体中文](docs/readme/README.zh-CN.md) · [日本語](docs/readme/README.ja.md) · [한국어](docs/readme/README.ko.md) · [Español](docs/readme/README.es.md) · [Français](docs/readme/README.fr.md) · [Deutsch](docs/readme/README.de.md) · [Português (Brasil)](docs/readme/README.pt-BR.md) · [Русский](docs/readme/README.ru.md)

# Desktop Simulator

**Simulate a Windows tablet: touch, rotation, resolution. No Visual Studio required.**

<img src="docs/images/demo.gif" alt="Claude Code on the host operating the simulator; the glow and badge show that an AI is in control" width="1100">

A reimplementation of the Windows Simulator that shipped with Visual Studio 2012/2013, built on Windows Child Sessions.<br>
Native C++ (Win32 + ATL), a single executable. No .NET, no Electron, no WebView.

[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
![Platform](https://img.shields.io/badge/platform-Windows%2011-0078D4)
![Language](https://img.shields.io/badge/C%2B%2B-20-00599C)
![Runtime](https://img.shields.io/badge/runtime-static%20CRT%20%2B%20ATL-lightgrey)

</div>

---

## Simulator

<div align="center">
<img src="docs/images/screenshot.jpg" alt="Left: the host's Windows 11. Right: the same Windows 11 build inside Desktop Simulator, in a Windows 8 tablet frame with the toolbar on the right" width="1100">
</div>

### Features

| Feature | Description |
|---|---|
| **Device frame** | Borderless, rounded Windows 8 tablet look. The physical Windows button sits on the bezel and sends the Windows key; drag anywhere on the frame to move the window |
| **Single-finger touch** | The mouse becomes real touch input, delivered over MS-RDPEI. Web pages receive Pointer Events with `pointerType: "touch"` |
| **Two-finger gestures** | Pinch to zoom and rotate, aimed with two on-screen dots and driven by the mouse wheel. Needs the AI control agent; the app offers to install it |
| **Edge swipe** | With single-finger touch on, drag from the frame into the screen. The frame does not move the window while any touch mode is on |
| **Rotation** | 90° clockwise or counter-clockwise. The window reshapes in place; the Windows button and front camera move to the matching edge |
| **Resolution** | The same nine presets as the original simulator, with physical size and scale factor simulated together |
| **Screenshot** | Saves a PNG to the desktop |
| **Always on top** | Frame and toolbar stay on top together |
| **Detached toolbar** | A small window docked beside the frame. Clicking it does not take focus, so keyboard input to the session is not interrupted |

### How it works

```mermaid
flowchart LR
    subgraph Host["Host (DesktopSimulator.exe)"]
        Skin["Device frame<br/>MainWindow"]
        Tool["Toolbar<br/>ToolbarWindow"]
        Touch["TouchController<br/>mouse → touch injection"]
        Rdp["RdpHost<br/>MsRdpClient10 ActiveX"]
        Skin --- Tool
        Skin --> Rdp
        Touch --> Rdp
    end
    Rdp -- "ConnectToChildSession<br/>localhost, CredSSP" --> Child["Child Session<br/>a full Windows desktop"]
    Touch -. "InjectTouchInput<br/>MS-RDPEI" .-> Child
```

- The picture comes from a **Child Session**: a nested local session built into Windows that shares the host's Windows installation, user profile and file system.
- Touch is injected into the app's own window with `InjectTouchInput`; the RDP control forwards it over MS-RDPEI. Touch itself needs no agent inside the session.
- Resolution, physical size, orientation and scale are applied live through `UpdateSessionDisplaySettings`, without reconnecting.

### Usage

On launch the app connects automatically and normally asks for nothing. Only when Windows cannot sign the Child Session in by itself (for example, Child Sessions were enabled after you signed in to Windows) does it show its own Windows Security window: enter the password of the current account there. Signing out of Windows and back in after enabling Child Sessions should remove the prompt. DesktopSimulator never asks for, reads or stores a password.

| Button | Action |
|---|---|
| <img src="docs/images/icons/close.png" width="24" alt="close"> <img src="docs/images/icons/minimize.png" width="24" alt="minimize"> | Close, minimize |
| <img src="docs/images/icons/topmost.png" width="24" alt="topmost"> | Always on top |
| <img src="docs/images/icons/touch.png" width="24" alt="touch"> | Single-finger touch on/off |
| <img src="docs/images/icons/pinch-zoom.png" width="24" alt="pinch-zoom"> | Pinch to zoom on/off |
| <img src="docs/images/icons/rotate-gesture.png" width="24" alt="rotate-gesture"> | Two-finger rotate on/off |
| <img src="docs/images/icons/rotate-clockwise.png" width="24" alt="rotate-clockwise"> <img src="docs/images/icons/rotate-counterclockwise.png" width="24" alt="rotate-counterclockwise"> | Rotate clockwise, counter-clockwise |
| <img src="docs/images/icons/resolution.png" width="24" alt="resolution"> | Choose resolution |
| <img src="docs/images/icons/zoom.png" width="24" alt="zoom"> | Zoom the window: fit to screen, 100%, 75%, 50% |
| <img src="docs/images/icons/screenshot.png" width="24" alt="screenshot"> | Screenshot to the desktop |
| <img src="docs/images/icons/ai-agent.png" width="24" alt="ai-agent"> | AI control settings |
| <img src="docs/images/icons/pause-ai.png" width="24" alt="pause-ai"> | Pause or resume AI control |

- The Windows key and `Alt+Tab` go straight into the session while the RDP window has focus.
- **Language** follows the preferred display languages in Windows settings, in order, and falls back to English. `--lang=<tag>` overrides it: `en`, `zh-TW`, `zh-CN`, `ja`, `ko`, `es`, `fr`, `de`, `pt-BR`, `ru`.
- **Ctrl+Alt+T** force-disables touch mode. While the RDP control has focus, keystrokes go into the session, so this escape hotkey is intercepted by the simulator itself.
- **Ctrl+Alt+P** pauses or resumes AI control from anywhere, even when the window is minimized.
- Closing the window only disconnects. The Child Session is not signed out, and its programs and state remain until the next connection.
- Signing out inside the session closes the simulator.

## AI control

An AI tool works inside the Child Session, a separate desktop of the same account: files are shared, open windows and input are not. It takes screenshots, clicks and types there without touching your own mouse, keyboard or windows.

**Not a sandbox.** The Child Session is the same Windows account: files, profile and network are shared, and only the desktop, windows and input are separate. The agent listens on `127.0.0.1` with a random token that only your account can read, but any program running as your account can use it. Treat it like any session you are signed into. [Security and install details](docs/security.md).

- **Isolated**: actions go through an agent inside the Child Session, not through the host's input, so you can keep working while the AI acts.
- **Visible**: while an AI is operating, a glow around the screen and a badge with the client's name appear, and fade about 2.5 seconds after it stops. Turn it off in Settings.
- **Stoppable**: the pause button (or Ctrl+Alt+P) makes the agent refuse every call and freezes the programs the AI started. Settings can end those programs or stop the agent. [Details](docs/security.md).
- **Any MCP client**: `sessionctl mcp` is an MCP server, with a shared skill for Claude, Codex and Gemini: [setup](docs/ai-setup.md).

### Set up with an AI tool

Paste this into Claude Code, Codex CLI or Gemini CLI. It downloads and installs DesktopSimulator itself, checking the download against the release's SHA-256. Normally nothing needs you; only if Windows asks for your password (see Usage) does it stop and ask. Manual steps: [setup](docs/ai-setup.md).

**What the prompt does:** downloads the release zip from GitHub and verifies its SHA-256 against the checksum published with the release; copies `DesktopSimulator.exe`, `sessionctl.exe` and `SessionAgent.exe` to `%LOCALAPPDATA%\DesktopSimulator\bin`; registers a per-user logon task that starts the agent only inside a Child Session; registers an MCP server named `desktop-simulator` in your AI tool. To remove it: use the Remove button in DesktopSimulator's Settings, delete that folder, and run your tool's `mcp remove desktop-simulator`.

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

## Requirements

- Windows 8.1 or later, Home included; developed on Windows 11 and also tested on Windows 8.1 and 10. On Home, the Remote Desktop settings page reports it as unsupported, but Child Sessions still work
- Remote Desktop connections not disabled (registry value `fDenyTSConnections` is 0, the default). Tools such as RDP Wrapper are not needed
- **Child Sessions** enabled. The app checks the first two items at startup and explains in the window what is missing
- A session signed in with an account password. Whether PIN sign-in works is still being verified; see "Limits of the original and improvements here" in [Feature spec](docs/features.md) (Traditional Chinese)

<details>
<summary>Check and enable Child Sessions</summary>

Microsoft documents only the API route, no settings switch: [`WTSEnableChildSessions`](https://learn.microsoft.com/windows/win32/api/wtsapi32/nf-wtsapi32-wtsenablechildsessions) enables it, [`WTSIsChildSessionsEnabled`](https://learn.microsoft.com/windows/win32/api/wtsapi32/nf-wtsapi32-wtsischildsessionsenabled) checks it.

Check (standard privileges):

```powershell
Add-Type -Namespace Wts -Name Api -MemberDefinition '[DllImport("wtsapi32.dll", SetLastError=true)] public static extern bool WTSIsChildSessionsEnabled(out bool enabled);'
$enabled = $false
[void][Wts.Api]::WTSIsChildSessionsEnabled([ref]$enabled)
$enabled
```

Enable, then sign out and back in. The documentation requires administrator rights; in testing it also succeeded from a non-elevated account on Windows 11 Home (build 26300):

```powershell
Add-Type -Namespace Wts -Name Api -MemberDefinition '[DllImport("wtsapi32.dll", SetLastError=true)] public static extern bool WTSEnableChildSessions(bool enable);'
[Wts.Api]::WTSEnableChildSessions($true)
```

</details>

## Build

Requires Visual Studio with the "Desktop development with C++" workload and ATL.

```powershell
msbuild DesktopSimulator.sln /p:Configuration=Release /p:Platform=x64
```

The output is `bin\x64\Release\DesktopSimulator.exe`. The CRT and ATL are statically linked, so no runtime needs to be installed.

## Known limits

- **No two-finger gestures** (pinch, rotate). The injector and the RDP input window both receive two contacts, but the remote side receives only one; the cause is inside `mstscax`. The investigation and possible directions are in [Feature spec](docs/features.md), section "Two-finger (pinch, rotate): shelved" (Traditional Chinese).
- **Screenshots capture the displayed pixels.** When the window is scaled down, the image is scaled back up to the session resolution, so detail lost in the downscale does not return.
- The session's keyboard layout is not synced with the local setting.
- Network and location simulation are not implemented.

## Documentation

[docs/features.md](docs/features.md) (Traditional Chinese) covers the comparison with the original's features, findings from reverse engineering and testing (each marked as documented, tested or inferred), the touch injection trade-offs, and the roadmap.

## License

[MIT](LICENSE) © 2026 Zentring LTD.

This project is not affiliated with Microsoft. Windows and Visual Studio are trademarks of Microsoft Corporation.

The names and logos of Claude, Codex and Gemini belong to their owners; see [TRADEMARKS.md](TRADEMARKS.md).

The wallpaper in the screenshot is fan art of Blue Archive. Copyright belongs to the original creator and rights holders, and is outside this project's MIT license.
