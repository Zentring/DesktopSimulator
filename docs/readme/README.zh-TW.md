<div align="center">

[English](../../README.md) · **繁體中文** · [简体中文](README.zh-CN.md) · [日本語](README.ja.md) · [한국어](README.ko.md) · [Español](README.es.md) · [Français](README.fr.md) · [Deutsch](README.de.md) · [Português (Brasil)](README.pt-BR.md) · [Русский](README.ru.md)

# Desktop Simulator

**模擬 Windows 平板：觸控、旋轉、解析度，不需要 Visual Studio。**

<img src="../images/demo.gif" alt="Claude Code 在主機上操作模擬器，畫面周圍的光暈與標章表示 AI 正在操作" width="1100">

重現 Visual Studio 2012／2013 隨附的 Windows 模擬器，底層改用 Windows 的 Child Session。<br>
純原生 C++（Win32＋ATL），單一執行檔，沒有 .NET、沒有 Electron、沒有 WebView。

[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](../../LICENSE)
![Platform](https://img.shields.io/badge/platform-Windows%2011-0078D4)
![Language](https://img.shields.io/badge/C%2B%2B-20-00599C)
![Runtime](https://img.shields.io/badge/runtime-static%20CRT%20%2B%20ATL-lightgrey)

</div>

---

## 模擬器

<div align="center">
<img src="../images/screenshot.jpg" alt="左：主機的 Windows 11。右：Desktop Simulator 內的同一版 Windows 11，外框為 Win8 平板樣式，右側為工具列" width="1100">
</div>

### 功能

| 功能 | 說明 |
|---|---|
| **裝置外框** | 無邊框、圓角的 Windows 8 平板外型。Windows 實體鍵在邊框上，按下即送出 Windows 鍵；按住外框任何地方可拖曳視窗 |
| **單指觸控** | 滑鼠轉成真正的觸控輸入，經 MS-RDPEI 送進遠端，網頁的 Pointer Events 收到的是 `touch` |
| **雙指手勢** | 捏合縮放與旋轉，以畫面上的兩個圓點定位、滑鼠滾輪操作。需要 AI 操控代理程式，沒安裝時會詢問是否安裝 |
| **邊緣滑入** | 單指觸控開啟時，從外框拖進畫面。任一觸控模式開啟時，外框不會拖動視窗 |
| **旋轉** | 順時針、逆時針 90°。視窗原地變形，Windows 鍵與前鏡頭跟著換邊 |
| **解析度** | 與原版模擬器相同的九組清單，連同實體尺寸與縮放比例一併模擬 |
| **截圖** | 存成 PNG 到桌面 |
| **置頂** | 外框與工具列一起置頂 |
| **獨立工具列** | 貼在外框旁的小視窗，點擊不搶焦點，遠端的鍵盤輸入不會中斷 |

### 運作方式

```mermaid
flowchart LR
    subgraph Host["主機（DesktopSimulator.exe）"]
        Skin["裝置外框<br/>MainWindow"]
        Tool["工具列<br/>ToolbarWindow"]
        Touch["TouchController<br/>滑鼠 → 觸控注入"]
        Rdp["RdpHost<br/>MsRdpClient10 ActiveX"]
        Skin --- Tool
        Skin --> Rdp
        Touch --> Rdp
    end
    Rdp -- "ConnectToChildSession<br/>localhost、CredSSP" --> Child["Child Session<br/>完整的 Windows 桌面"]
    Touch -. "InjectTouchInput<br/>MS-RDPEI" .-> Child
```

- 畫面來自 **Child Session**：Windows 內建的本機巢狀工作階段，與主機共用同一個 Windows、使用者設定檔與檔案系統。
- 觸控由 `InjectTouchInput` 注入到自己的視窗，RDP 控制項再以 MS-RDPEI 轉送，觸控本身不需要在遠端執行任何代理程式。
- 解析度、實體尺寸、方向與縮放透過 `UpdateSessionDisplaySettings` 即時套用，不必重新連線。

### 使用

啟動後會自動連線，正常情況不會要求輸入任何東西。只有 Windows 無法自行登入 Child Session 時（例如在登入 Windows 之後才啟用 Child Session），才會跳出 Windows 自己的安全性視窗，請在那裡輸入目前帳號的密碼。啟用 Child Session 之後，登出 Windows 再重新登入，應該就不會再出現。DesktopSimulator 不會要求、讀取或儲存密碼。

| 按鈕 | 功能 |
|---|---|
| <img src="../images/icons/close.png" width="24" alt="close"> <img src="../images/icons/minimize.png" width="24" alt="minimize"> | 關閉、最小化 |
| <img src="../images/icons/topmost.png" width="24" alt="topmost"> | 置頂 |
| <img src="../images/icons/touch.png" width="24" alt="touch"> | 單指觸控開關 |
| <img src="../images/icons/pinch-zoom.png" width="24" alt="pinch-zoom"> | 捏合縮放開關 |
| <img src="../images/icons/rotate-gesture.png" width="24" alt="rotate-gesture"> | 雙指旋轉開關 |
| <img src="../images/icons/rotate-clockwise.png" width="24" alt="rotate-clockwise"> <img src="../images/icons/rotate-counterclockwise.png" width="24" alt="rotate-counterclockwise"> | 順時針、逆時針旋轉 |
| <img src="../images/icons/resolution.png" width="24" alt="resolution"> | 選擇解析度 |
| <img src="../images/icons/zoom.png" width="24" alt="zoom"> | 視窗縮放：符合螢幕、100%、75%、50% |
| <img src="../images/icons/screenshot.png" width="24" alt="screenshot"> | 截圖到桌面 |
| <img src="../images/icons/ai-agent.png" width="24" alt="ai-agent"> | AI 操控設定 |
| <img src="../images/icons/pause-ai.png" width="24" alt="pause-ai"> | 暫停或恢復 AI 操控 |

- Win 鍵與 Alt＋Tab 在 RDP 視窗有焦點時直接送進遠端。
- **語言**依 Windows 設定的顯示語言順序，取第一個有支援的，都沒有則用英文。命令列加 `--lang=<標籤>` 可強制指定：`en`、`zh-TW`、`zh-CN`、`ja`、`ko`、`es`、`fr`、`de`、`pt-BR`、`ru`。
- **Ctrl＋Alt＋T**：強制關閉觸控模式。RDP 控制項有焦點時按鍵會被送進遠端，這是模擬器自己攔下的逃生熱鍵。
- **Ctrl+Alt+P** 隨時暫停或恢復 AI 操控，視窗縮小時也有效。
- 關閉視窗只會中斷連線，不登出 Child Session，session 內的程式與狀態會保留到下次連線。
- 在 session 內登出，模擬器會自動結束。

## AI 操控

AI 工具在 Child Session 裡工作：同一個帳號的獨立桌面，檔案共用，開著的視窗與輸入不共用。它在裡面截圖、點擊、輸入，不會碰到你自己的滑鼠、鍵盤與視窗。

**這不是沙盒。** Child Session 是同一個 Windows 帳號：檔案、使用者設定檔與網路都是共用的，只有桌面、視窗與輸入是分開的。代理程式在 `127.0.0.1` 上以隨機 token 監聽，token 只有你的帳號讀得到，但任何以你的帳號執行的程式都能使用它。把它當成任何一個你已登入的工作階段看待。[安全與安裝細節](../security.md)（英文）。

- **隔離**：動作經由 Child Session 內的代理程式送出，不走主機的輸入，AI 操作時你可以繼續做自己的事。
- **看得見**：AI 操作時，畫面周圍會出現光暈與標有用戶端名稱的標章，停止約 2.5 秒後淡出，可在設定關閉。
- **可隨時喊停**：暫停鈕（或 Ctrl+Alt+P）讓代理程式拒絕所有呼叫，並凍結 AI 啟動的程式。設定視窗可結束那些程式或停止代理程式。[詳情](../security.md)（英文）。
- **任何 MCP 用戶端**：`sessionctl mcp` 是 MCP 伺服器，並附 Claude、Codex、Gemini 通用的技能：[設定方式](../ai-setup.md)。

### 用 AI 工具設定

貼到 Claude Code、Codex CLI 或 Gemini CLI。AI 會自己下載並安裝 DesktopSimulator，並用發行版的 SHA-256 檢查下載內容。正常情況不需要你動手，只有 Windows 要你輸入密碼時（見使用），它才會停下來請你操作。手動步驟：[設定方式](../ai-setup.md)。

**提示詞做了什麼：** 從 GitHub 下載發行版 zip，並用發行版附的校驗碼驗證 SHA-256；把 `DesktopSimulator.exe`、`sessionctl.exe`、`SessionAgent.exe` 複製到 `%LOCALAPPDATA%\DesktopSimulator\bin`；註冊一個每位使用者的登入工作，只在 Child Session 內啟動代理程式；在你的 AI 工具中註冊名為 `desktop-simulator` 的 MCP 伺服器。要移除：在 DesktopSimulator 的設定按「移除」、刪除該資料夾，並執行你的工具的 `mcp remove desktop-simulator`。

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

## 需求

- Windows 8.1 以上（含家用版；在 Windows 11 上開發，並在 Windows 8.1、10 上測試。家用版的「遠端桌面」設定頁雖顯示不支援，Child Session 仍可使用）
- 遠端桌面連線未被停用（登錄 `fDenyTSConnections` 為 0，預設即是）。不需要 RDP Wrapper 一類的修改工具
- 已啟用 **Child Session**。啟動時會檢查前兩項，沒滿足會在視窗內說明
- 以帳號密碼登入的工作階段。以 PIN 登入時是否可行尚在驗證，細節見 [功能規格](../features.md) 的「原版的限制與本專案的改進」

<details>
<summary>檢查與啟用 Child Session</summary>

微軟只提供 API 這條路，沒有文件記載的設定開關：[`WTSEnableChildSessions`](https://learn.microsoft.com/windows/win32/api/wtsapi32/nf-wtsapi32-wtsenablechildsessions) 啟用，[`WTSIsChildSessionsEnabled`](https://learn.microsoft.com/windows/win32/api/wtsapi32/nf-wtsapi32-wtsischildsessionsenabled) 檢查。

檢查（一般權限）：

```powershell
Add-Type -Namespace Wts -Name Api -MemberDefinition '[DllImport("wtsapi32.dll", SetLastError=true)] public static extern bool WTSIsChildSessionsEnabled(out bool enabled);'
$enabled = $false
[void][Wts.Api]::WTSIsChildSessionsEnabled([ref]$enabled)
$enabled
```

啟用，之後登出再登入。文件註明需要系統管理員；實測在 Windows 11 家用版（26300）以未提升權限的帳號也成功：

```powershell
Add-Type -Namespace Wts -Name Api -MemberDefinition '[DllImport("wtsapi32.dll", SetLastError=true)] public static extern bool WTSEnableChildSessions(bool enable);'
[Wts.Api]::WTSEnableChildSessions($true)
```

</details>

## 建置

需要 Visual Studio（含「使用 C++ 的桌面開發」工作負載與 ATL）。

```powershell
msbuild DesktopSimulator.sln /p:Configuration=Release /p:Platform=x64
```

輸出在 `bin\x64\Release\DesktopSimulator.exe`。CRT 與 ATL 為靜態連結，不需要另外安裝執行階段。

## 已知限制

- **不支援雙指手勢**（捏合、旋轉）。注入端與 RDP 輸入視窗都已確認收得到兩指，但遠端只收到一指，原因在 `mstscax` 內部。調查過程與可行方向記錄在 [功能規格](../features.md) 的「雙指（捏合、旋轉）：擱置」。
- **截圖是目前顯示的像素**，視窗縮小顯示時會放大回工作階段解析度，細節已在縮小時丟失。
- 遠端的鍵盤配置不會同步本機設定。
- 模擬網路與模擬定位尚未實作。

## 文件

[docs/features.md](../features.md) 收錄原版功能對照、逆向與實測的發現（標有文件、實測、推測三種來源）、觸控注入的設計取捨，以及路線圖。

## 授權

[MIT](../../LICENSE) © 2026 Zentring LTD.

本專案與 Microsoft 無關。Windows、Visual Studio 為 Microsoft Corporation 的商標。

截圖中的桌布為《蔚藍檔案》（Blue Archive）的同人圖，著作權屬原作者與版權方，不在本專案的 MIT 授權範圍內。
