---
name: desktop-simulator
description: Operate an isolated Windows Child Session (DesktopSimulator) to test software without touching the user's own desktop - take screenshots, read the UI controls, click, type, press keys, drag and scroll. Use when asked to try, test or demo something on a clean or isolated Windows desktop, in the Windows tablet simulator, or when the desktop-simulator MCP tools or the sessionctl command are available.
---

# DesktopSimulator: drive an isolated Windows desktop

DesktopSimulator shows a Windows Child Session (a second, separate desktop of the same machine) in a window. An agent inside that session lets you see and operate it. The owner's real mouse and keyboard are never used, so you can act without interrupting them.

## Tools

Prefer the MCP tools (server `desktop-simulator`). If they are not connected but you can run commands, `sessionctl.exe` does the same from a shell (`%LOCALAPPDATA%\DesktopSimulator\bin\sessionctl.exe`).

| Purpose | MCP tool | sessionctl |
|---|---|---|
| Look at the screen | `screenshot` | `shot <file.png>` |
| List controls with click points | `ui_tree` | `tree [--desktop] [--depth n]` |
| Click | `click` (`button`, `double`) | `click x y [--right\|--middle] [--double]` |
| Move or hold the pointer | `mouse` | `mouse move\|down\|up ...` |
| Drag | `drag` | `drag x1 y1 x2 y2` |
| Wheel | `scroll` (`dy` > 0 is up) | `scroll dy [--dx n] [--at x y]` |
| Enter text | `type_text` | `type <text>` |
| Shortcuts and function keys | `press_keys` | `key <keys>` |
| Session id and size | `session_info` | `info` |
| Start a program or open a file in the session | `launch_program` (`file`, `args`, `dir`) | `launch <file> [args...] [--dir folder]` |
| Check or end programs you started | `list_jobs`, `end_job` (`id`) | `jobs`, `end <id>` |
| Open the simulator and wait for the agent | `start_simulator` (`minimized`) | `start [--minimized]` |
| End the session | `logout` | `logout [--force]` |

## Work in a loop

1. Look: `ui_tree` for named controls and their click centers `@(x,y)`; `screenshot` for anything drawn rather than exposed as controls (canvases, games, custom UI) and to confirm results.
2. Act with one tool call.
3. Look again before the next step. If `screenshot` returns a file path instead of an image (the user chose file delivery), open that PNG to see the screen. Windows and menus take a moment to appear, so if the screenshot looks unchanged, look once more before repeating the action.

Coordinates are pixels of the Child Session screen with the origin at the top left. They are not the host's pixels and not the pixels of the DesktopSimulator window.

## Text and keys

- Use `type_text` for any text. It works for every language and ignores the keyboard layout and the IME.
- Use `press_keys` only for shortcuts and function keys. Keys joined by `·` are pressed together (`CTRL·C`), steps are separated by a space or `→` (`CTRL·A CTRL·C`, `WIN → ENTER`). Named keys: CTRL ALT SHIFT WIN ENTER ESC TAB SPACE BACKSPACE DELETE HOME END PGUP PGDN UP DOWN LEFT RIGHT F1-F12.
- `press_keys` sends physical keys. With a Chinese IME active, letters are captured for composition and never reach the field, so type text instead.
- Never send `SHIFT` alone: it toggles the IME between Chinese and English.

## Common moves

- Run something: `launch_program` (it opens the program or file in the session directly). Use `WIN·R`, `type_text` the command, `ENTER` only when the shell has no Run dialog or you need the program to start the way the user would.
- Long-running program: `launch_program` returns at once with a job id. Poll `list_jobs` until its state is `exited` (the exit code is there); it does not wait for you. Take a screenshot to see what it shows. Use `end_job` only for programs you started and no longer need.
- If a tool fails with "The user paused AI control", stop, tell the user and wait. Do not look for another way around it.
- Close the active window: `ALT·F4`. Dismiss a menu or dialog: `ESC`.
- Context menu: `click` with `button: right`.
- Select a range with the mouse, or move an icon: `drag`.
- Scroll a list: `scroll` with `x`,`y` over the list, because the wheel goes to the window under the pointer.

## Limits to remember

- `ui_tree` cannot read windows running as administrator, and custom-drawn UI may be missing from it; use the screenshot there.
- It is the same Windows account as the owner but a separate session: programs and documents open on the owner's desktop are not there, and files are shared.
- Only one Child Session exists at a time.
- If a tool fails because the agent is not reachable, the message says which situation it is. When the simulator is closed (no Child Session, or the window is not open), call `start_simulator` once: it opens DesktopSimulator and waits for the agent. It cannot type the user's Windows password, so when the message says the sign-in or Windows Security window is waiting, or AI control is not installed, or the agent did not start, stop calling tools, tell the user, and wait for them to say it is fixed. Retrying in a loop looks like the software is broken. The only exception is a Child Session that signed in a moment ago: wait about 15 seconds and retry once. Do not try to work around it.
- Do not `logout` unless the user asks. It ends the session and everything running in it.
