# Security and install details

What DesktopSimulator installs, what runs where, and what an AI tool can do with it. For the setup steps see [ai-setup.md](ai-setup.md).

## Not a sandbox

The Child Session is the **same Windows account** as yours. Files, the user profile and the network are shared; only the desktop, the windows and the input are separate. Anything an AI tool does in the Child Session it could also do as you, so treat it like any other session you are signed into. Do not use it to contain code you do not trust.

## What the install does

Choosing **Install** in DesktopSimulator's Settings, or running `DesktopSimulator.exe --install-ai` (what the setup prompt does), changes the following. The install itself needs no administrator rights.

| What | Where |
|---|---|
| `DesktopSimulator.exe`, `sessionctl.exe`, `SessionAgent.exe` | `%LOCALAPPDATA%\DesktopSimulator\bin` |
| A scheduled task `DesktopSimulatorSessionAgent`: logon trigger for your account only, runs with your normal (non-elevated) rights | Task Scheduler |
| Settings (`settings.ini`), the agent's connection file (`agent.json`), its log (`agent.log`), saved screenshots | `%LOCALAPPDATA%\DesktopSimulator` |
| An MCP server named `desktop-simulator` that runs `sessionctl.exe mcp` | your AI tool's own configuration (the setup prompt adds it with the tool's `mcp add` command) |

No service or driver is installed.

**One machine-wide setting is separate from the install:** DesktopSimulator itself needs Windows Child Sessions enabled (`WTSEnableChildSessions`). If they are off, the app asks first, and only then enables them, using a UAC prompt when the system requires administrator rights. This is part of using the simulator at all, not of the AI install, and the AI tools cannot trigger it. To turn it off again, call `WTSEnableChildSessions(false)` and sign out (see the README).

## What runs, and who can talk to it

- **`SessionAgent.exe`** starts at sign-in, but only does anything inside a Child Session. In any other session it exits at once.
- It listens on **`127.0.0.1:47980`** only, so other computers on the network cannot reach it. Every request needs a random bearer token, generated at each start and stored in `agent.json`, which is readable only by your account.
- **Any program running as your account can read that token and use the agent.** The token keeps other users and other machines out; it does not separate programs of the same user.
- `sessionctl.exe` and the MCP server read `agent.json` and call the agent. The simulator window itself does not need the agent for the picture or for touch.

## What an AI tool can do through it

Take screenshots and read the controls of the Child Session, move the mouse, click, type, press keys, **start programs and open files** there, list and end the programs it started, and sign out of the Child Session. It cannot reach your own desktop through these tools. Programs it starts run as you.

While an AI is operating, the simulator shows a glow around the screen and a badge with the client's name (switchable in Settings). The name is reported by the client itself and is a display hint, not proof of identity.

## Pausing and stopping the AI

Three controls, from lightest to heaviest. None of them exists as an AI tool.

| Control | Where | What it does |
|---|---|---|
| **Pause** | toolbar button, **Ctrl+Alt+P** | The agent refuses every tool call (the AI is told the user paused and to wait) and freezes the programs the AI started. Press again to resume and thaw. Programs you opened yourself are not touched. |
| **End programs** | Settings | Ends every program the AI started with `launch_program`, including what they started. |
| **Stop** | Settings | Ends the agent until the next Child Session sign-in. Frozen programs are thawed first; programs keep running. |

Signing out of the Child Session is the only control that also closes programs you opened there.

Limit: these controls reach the agent over the same local port and token as the AI tools. The tools offered to the AI (`sessionctl`, the MCP server) have no resume or stop, so a client that follows the rules is held. A program with shell access running as your account can read the token and call the agent directly, which also means it could resume. Use **Stop**, or sign out of the Child Session, when you do not trust the client.

## Passwords

DesktopSimulator never asks for, reads or stores a password, and there is no code path for it. Normally the Child Session signs in on its own. If Windows cannot do that (for example, Child Sessions were enabled after you signed in to Windows), Windows shows **its own** Windows Security window and you type the password there.

## Checking a download

Each release publishes `DesktopSimulator-x64.zip` and `DesktopSimulator-x64.zip.sha256`. The zip is built by GitHub Actions from the tagged source (see `.github/workflows/build.yml`).

```powershell
$expected = (Get-Content .\DesktopSimulator-x64.zip.sha256).Split(' ')[0]
$actual = (Get-FileHash .\DesktopSimulator-x64.zip -Algorithm SHA256).Hash
$expected -ieq $actual
```

The checksum is published next to the zip, so it detects a corrupted or truncated download, not a tampered release. If that matters to you, build from source (Visual Studio, the steps are in the README) and compare.

## Removing it

1. In DesktopSimulator's Settings, choose **Remove**. This deletes the scheduled task and the files in `bin`.
2. Remove the MCP server from your AI tool (`claude mcp remove desktop-simulator`, `codex mcp remove desktop-simulator` or `gemini mcp remove desktop-simulator`), and the `desktop-simulator` skill folder if you installed it.
3. Optionally delete `%LOCALAPPDATA%\DesktopSimulator` for settings and logs.

Signing out of the Child Session ends the agent immediately.
