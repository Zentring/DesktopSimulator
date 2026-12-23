# Connect an AI tool

DesktopSimulator lets an AI tool see and operate the Child Session without touching your own mouse and keyboard. `sessionctl.exe` ships inside `DesktopSimulator.exe` and doubles as an MCP server (`sessionctl mcp`). Any MCP client works; the steps below cover Claude Code, Codex CLI and Gemini CLI. The architecture and the full command list are in [features.md](features.md).

## 1. Install AI control

1. Open DesktopSimulator and connect to the Child Session.
2. Choose the robot icon on the toolbar, then **Install**. This unpacks the tools and registers the agent to start whenever a Child Session signs in.
3. The settings window shows the path of `sessionctl.exe`, usually `C:\Users\<you>\AppData\Local\DesktopSimulator\bin\sessionctl.exe`. Use **Copy path** and substitute it below.
4. If a Child Session is already open, DesktopSimulator offers to sign it out and reopen itself: choose **Sign out and reopen**. This closes every program open in the Child Session. The agent is started by a sign-in task, so a Child Session that was already signed in before you installed does not have it. Closing the window is not enough, because that only disconnects.

Without a window, an AI tool can do all of this itself, and the same steps update an existing install: download the release zip and its `.sha256` file, check the zip against the checksum (stop on a mismatch), extract it to a temporary folder, and run `DesktopSimulator.exe --install-ai` from there. It opens no window, installs the same way as the button, copies the simulator itself and the tools to `%LOCALAPPDATA%\DesktopSimulator\bin` (so the temporary folder can be deleted, and the AI always starts that copy whichever one you run), prints the result to a redirected stdout (in PowerShell pipe it to `Out-String` so the call waits), and exits with code 0 on success.

The agent only runs inside the Child Session, and only while its window is connected. When it is not, tool calls fail with a message saying so. The AI can open DesktopSimulator itself (`start_simulator`, or `sessionctl start`) after **Install**; normally nothing needs you. Only if Windows itself asks for your password (it shows its own Windows Security window, for example when Child Sessions were enabled after you signed in) do you type it there; DesktopSimulator never sees it.

## 2. Add the MCP server

Use the full path from step 1.3. Quote it, since it may contain spaces.

**Claude Code**

```
claude mcp add --scope user desktop-simulator -- "C:\Users\<you>\AppData\Local\DesktopSimulator\bin\sessionctl.exe" mcp
```

**Codex CLI**

```
codex mcp add desktop-simulator -- "C:\Users\<you>\AppData\Local\DesktopSimulator\bin\sessionctl.exe" mcp
```

or in `~/.codex/config.toml`:

```toml
[mcp_servers.desktop-simulator]
command = 'C:\Users\<you>\AppData\Local\DesktopSimulator\bin\sessionctl.exe'
args = ["mcp"]
```

**Gemini CLI**

```
gemini mcp add desktop-simulator "C:\Users\<you>\AppData\Local\DesktopSimulator\bin\sessionctl.exe" mcp
```

or in `~/.gemini/settings.json`:

```json
{
  "mcpServers": {
    "desktop-simulator": {
      "command": "C:\\Users\\<you>\\AppData\\Local\\DesktopSimulator\\bin\\sessionctl.exe",
      "args": ["mcp"]
    }
  }
}
```

Restart the tool and list its MCP servers to confirm `desktop-simulator` is connected. It offers fourteen tools: `screenshot`, `ui_tree`, `click`, `mouse`, `drag`, `scroll`, `type_text`, `press_keys`, `session_info`, `launch_program`, `list_jobs`, `end_job`, `start_simulator` and `logout`.

Programs started with `launch_program` are tracked as jobs, so a long-running one can be checked with `list_jobs` (running, suspended or exited with its exit code) and ended with `end_job`. `launch_program` itself never waits for the program to finish.

### Pausing the AI

The pause button on the simulator toolbar (or **Ctrl+Alt+P**, which works even when the window is minimized) makes the agent refuse every tool call and freezes the programs the AI started; press it again to resume and thaw them. The AI is told that the user paused and to wait. In Settings, **End programs** ends everything the AI started, and **Stop** ends the agent until the next Child Session sign-in. Neither button exists as an AI tool.

## 3. Add the skill (optional)

The server already sends its usage instructions to the client when it connects. The skill adds a fuller guide and lets the tool pick it up by task. The same `SKILL.md` format works for all three tools: copy the folder [`skills/desktop-simulator`](../skills/desktop-simulator/SKILL.md) (also in the release zip) to

| Tool | User-level folder |
|---|---|
| Claude Code | `~/.claude/skills/desktop-simulator/` |
| Codex CLI | `~/.codex/skills/desktop-simulator/` (or `.agents/skills/` inside a repository) |
| Gemini CLI | `~/.gemini/skills/desktop-simulator/` (Agent Skills may need enabling in its settings) |

Without MCP, the skill still works for any tool that can run commands: it falls back to `sessionctl` in the shell.

## Without a skill folder

Tools that read a context file (`CLAUDE.md`, `AGENTS.md`, `GEMINI.md`) can use a short pointer instead:

```markdown
For tasks that should run in an isolated Windows desktop, use the `desktop-simulator` MCP tools
(screenshot, ui_tree, click, type_text, press_keys, drag, scroll). Look with ui_tree or screenshot
before and after every action, enter text with type_text, and never log out unless asked.
```

## Screenshot delivery

By default the `screenshot` tool returns the picture inside the reply, so it goes straight to the model. The **Settings** window (gear or robot button on the toolbar) can switch it to **Saved as file**: the PNG is written to `%LOCALAPPDATA%\DesktopSimulator\screenshots` (the latest 20 are kept) and the reply carries only the path, for the client to open.

Switch only if needed:
- the client drops or cannot show images that tools return;
- the client rejects large replies (a 1366 × 768 screenshot is about 3 MB as base64);
- you want the screenshots kept as a test record.

The change applies to the next screenshot; no restart of the AI tool is needed.

## Notes

- The Child Session is the same Windows account as yours, only a separate session. Files are shared; open programs are not.
- The agent listens on `127.0.0.1:47980` with a random token that only the same user can read. Any program running as your account can use it, so treat the Child Session like any other session you are signed into.
- Windows running as administrator cannot be read by `ui_tree`; use `screenshot` for those.
