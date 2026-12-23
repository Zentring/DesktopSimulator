# 功能規格與路線圖

目標：重現 Visual Studio 2012／2013 隨附的 Windows 模擬器，底層改用 Windows 的 Child Session（Windows 8 起就有，本專案只用 `IMsRdpClient9` 以內的方法，所以 Windows 8.1 以上都能跑；目前在 Windows 11 與 8.1 實測，Windows 8 與 Windows 10 尚未逐版驗證），不依賴 Visual Studio，也不需要被除錯的 App。

資料來源標記：

- **[文件]** 微軟官方文件（VS 2015／2019 版，操作邏輯與 2013 一致）
- **[實測]** 在 VS 2013 RTM、Windows 11 上實際執行並以 UI Automation 或截圖確認
- **[推測]** 尚未驗證

## 外觀 [實測]

- 螢幕外圍有深色邊框，呈現平板外型。
- 邊框下緣中央有一顆 Windows 按鈕（`WindowsButton`）。
- 右側為垂直工具列。旋轉螢幕時，工具列會換到其他邊（視窗內有四個方向各一份）。
- 螢幕內是完整的 Windows 桌面（工作列、開始按鈕、檔案總管），與主機共用同一個 Windows、使用者設定檔與檔案系統。
- 右上角有一組白字計數器（顯示「032 000」），用途不明，見「待查」。

## 工具列

順序依 UI Automation 實測，空行代表分組。

| 內部代號 | 功能 | 操作 |
|---|---|---|
| `WindowControls.Minimize` | 最小化 | |
| `SetTopmost` | 置頂 | Toggle Topmost Window [文件] |
| | | |
| `Touch.Stop` | 滑鼠模式 | 一般滑鼠操作 [文件] |
| `Touch.StartOneContact` | 單指觸控 | 見下方 |
| `Touch.PinchZoomMode` | 捏合縮放 | 見下方 |
| `Touch.RotateMode` | 旋轉手勢 | 見下方 |
| | | |
| `Rotate.Right` | 順時針旋轉 90 度 | |
| `Rotate.Left` | 逆時針旋轉 90 度 | |
| | | |
| `Resolution` | 變更解析度 | 見下方 |
| | | |
| `Location` | 模擬定位 | VS 2013 有，VS 2015 起移除 [文件] |
| | | |
| `Screenshot` | 截圖到剪貼簿 | 以模擬器目前解析度擷取 [文件] |
| `Screenshot.Settings` | 截圖設定 | 選擇儲存位置 [文件] |
| | | |
| `Network` | 網路屬性 | 見下方 |
| | | |
| `Help` | 說明 | |

本專案在截圖之後多一顆「AI 操控」按鈕（機器人圖示），開啟設定視窗，見「AI 操控」一節。原版沒有對應功能。

## 觸控操作 [文件]

核心是**靶心圖示加滑鼠滾輪**，不是單純的按鈕。

- **單指觸控**：畫面出現單一靶心圖示，移動滑鼠定位。按住左鍵啟動觸控；按一下是輕觸，按住拖曳是滑動。
- **捏合縮放**：畫面出現雙靶心圖示，代表兩根手指。
  1. 移動滑鼠，把圖示放到目標上。
  2. 轉滾輪，調整兩指間距。
  3. 按住左鍵並向後滾是放大，向前滾是縮小。
- **旋轉手勢**：同樣是雙靶心圖示。
  1. 轉滾輪，設定兩指起始角度。
  2. 按住左鍵並向後滾是逆時針，向前滾是順時針。
  3. 一個靶心會繞著另一個旋轉，顯示旋轉量。

## 螢幕旋轉 [文件]

- 轉 90 度切換直向與橫向。
- 旋轉後若有一邊超出螢幕，視窗自動縮小，轉回來不會還原。

## 變更解析度 [文件]

- 從清單選擇，項目格式為「螢幕英吋, 寬 x 高 (長寬比, 縮放)」。
- 同時模擬實體尺寸與解析度，觸控座標會換算到所選尺寸。
- 模擬解析度與視窗大小是兩回事：實測模擬畫面為 1366×768，視窗內縮放顯示。
- 完整清單 [實測，取自原版選單]，縮放比例是原版各項的固定值：

| 螢幕 | 解析度 | 長寬比 | 縮放 |
|---|---|---|---|
| 7" | 1920 × 1200 | 16:10 | 140% |
| 7.5" | 1440 × 1080 | 4:3 | 140% |
| 10.6" | 1024 × 768 | 4:3 | 100% |
| 10.6" | 1366 × 768 | 16:9 | 100% |
| 10.6" | 1920 × 1080 | 16:9 | 140% |
| 10.6" | 2560 × 1440 | 16:9 | 180% |
| 12" | 1280 × 800 | 16:10 | 100% |
| 23" | 1920 × 1080 | 16:9 | 100% |
| 27" | 2560 × 1440 | 16:9 | 100% |

## 視窗縮放 [原版有、本專案自行實作]

- 工具列的放大鏡按鈕開下拉清單：符合螢幕、100%、75%、50%。只改視窗大小，模擬的解析度與實體尺寸不變。
- 預設是「符合螢幕」：放得下就 100%，放不下才等比例縮小（旋轉或換解析度造成視窗超出螢幕時也是這條路）。
- 選的比例不會超過螢幕放得下的上限：`min(符合螢幕的比例, 選的比例)`。比例只在目前這次執行有效，不寫入設定。
- 畫面縮放由 RDP 控制項的 SmartSizing 負責，觸控座標沿用視窗縮小時既有的換算。截圖仍是「目前顯示的像素」放大回工作階段解析度，縮得越小細節丟得越多。
- 用途：螢幕小，或要把模擬器與其他視窗並排。

## 網路屬性 [文件]

開啟「設定網路屬性」對話框，勾選「使用模擬的網路屬性」後設定：

- 設定檔名稱
- 網路成本類型
- 資料限制狀態旗標（接近限制、超過限制、未達限制）
- 漫遊狀態

這組屬性只對 WinRT／UWP 的網路成本 API 有意義，對一般桌面程式沒有作用。優先順序低。

## 模擬定位 [推測]

VS 2013 有，細節待查。實測發現安裝了 `SensorsSimulatorDriver`（UMDF 感測器模擬驅動），原版很可能透過虛擬感測器提供定位，我們自行實作的成本高，列為選配。

## 鍵盤 [文件]

- Ctrl+Alt+↑：焦點移到工具列，↑／↓ 在按鈕間移動。
- Ctrl+Alt+F4：關閉模擬器。

## 送鍵 [實測]

- `IMsRdpClientNonScriptable::SendKeys` 文件寫「資料同 WM_KEYDOWN 的 lParam」，**實測不是**：照 lParam 排列送 Windows 鍵時，遠端把它解讀成 NumLock，開始功能表沒反應。
- 可用的格式：資料為掃描碼本身，擴充鍵再加 0x100（左 Windows 鍵為 0x15B），按下或放開由 `pbArrayKeyUp` 陣列決定。
- 一次呼叫最多 20 個按鍵 [文件]。

## 系統鍵轉送 [實測]

- `KeyboardHookMode`（在 `get_SecuredSettings2` 取得的 `IMsRdpClientSecuredSettings` 上，不在 AdvancedSettings）預設為 2，只在全螢幕時把 Win 鍵、Alt+Tab 等系統組合鍵轉給遠端。視窗模式下這些鍵會由主機處理。
- 連線前設為 1 後，控制項有鍵盤焦點時，實體 Win 鍵與 Alt+Tab 都進入遠端；焦點在別處時仍由主機處理。
- `Ctrl+Alt+Del` 是 Windows 的安全序列，不受此設定影響。

## 視覺效果 [實測]

- 只用控制項的預設值連線時，Child Session 會像遠端桌面一樣關掉大多數視覺效果。
- 連線前關閉 `BandwidthDetection`、`NetworkConnectionType` 設為 LAN，`PerformanceFlags` 只開字型平滑與桌面合成、不設任何 `TS_PERF_DISABLE_*`，效果即保留。三項是一起套用的，沒有逐項驗證哪一項必要。
- 這是模擬器這條連線的用戶端設定，不改登錄檔或群組原則，`mstsc` 連線不受影響。

## 觸控注入 [實測]

- **架構已確定**：觸控以 `InjectTouchInput` 注入到**我們自己的視窗**，RDP 控制項以 MS-RDPEI 轉送進 Child Session，觸控不需要遠端代理程式（AI 操控另有代理程式，見該節）。測試頁（Edge／Chrome 的 Pointer Events）同時看到 `touch` 與 `mouse` 事件，確認觸控真的以觸控身分抵達遠端。
- `RDP 控制項預設轉送觸控`（`DisableTouchRemoting` 預設 False）[文件]。
- `InitializeTouchInjection` 在連線**之前**呼叫（虛擬觸控裝置）。是否為必要條件未單獨驗證。
- 滑鼠要在觸控模式下被擋住，遠端才不會收到 `mouse` 事件。試過的做法：
  - `WH_MOUSE`（執行緒層級）：擋不住。
  - `WH_MOUSE_LL`（全系統）：擋得住，但連游標移動也吞掉，游標進不了螢幕區。
  - 蓋一層幾乎透明的輸入攔截視窗，靠 `WM_NCHITTEST` 回傳 `HTTRANSPARENT` 讓觸控穿透：失敗。`GetCurrentInputMessageSource` 在該訊息內回報 `IMDT_UNAVAILABLE`（系統用 SendMessage 送出），分不出輸入來源；注入的觸控落在攔截視窗上，被升級成滑鼠訊息後又被轉成觸控，形成迴圈，游標被反覆搬動。
  - **採用，已實測成功**：取代 RDP 控制項輸入視窗 `IHWindowClass` 的視窗程序（微軟的模擬器同做法，其日誌字串為 `SetTouchInjectionWndProc: Subclassing window with TouchInjectionWndProc`）。滑鼠（`WM_POINTER` 的 `PT_MOUSE`，以及舊式滑鼠訊息）在視窗程序內轉成觸控注入並吞掉；觸控原樣放行。
- `IHWindowClass` 連線之後才出現，且在**控制項自己的執行緒**上，`SetWindowSubclass` 會失敗，必須用 `SetWindowLongPtr(GWLP_WNDPROC)`。視窗程序因此在非 UI 執行緒上執行，共用狀態需保護。
- 觸控放開（`POINTER_FLAG_UP`）的座標必須等於上一次更新的座標，否則注入失敗並取消所有接觸點 [文件]。
- 注入觸控可能移動邏輯游標 [文件]；觸控模式下游標固定顯示準心。
- 逃生熱鍵 `Ctrl+Alt+T`（`RegisterHotKey`）強制關閉觸控模式。RDP 控制項聚焦時按鍵會被送進遠端，所以不能靠一般的視窗快速鍵。
- 逆向微軟模擬器（`Microsoft.Windows.Simulator.Utilities.dll`，只讀字串）得知：它有 TouchEmulator（模式、接觸點數、滾輪縮放係數與旋轉係數）與虛擬觸控裝置，並用 D3D11 繪製接觸點。`Simulator.exe` 使用 `KeyboardHookMode` 與 `UpdateSessionDisplaySettings`；遠端的 Service 使用 `SendInput`。
- **已知限制（暫不處理）**：每放開一次觸控，遠端網頁會多收到一個 `mouse` 指標移動，座標等於放開點。吞掉本機的滑鼠訊息（含觸控升級的）後是否仍存在未能判讀；可能是遠端 Windows 在觸控結束時自己移動游標。實際操作上看不出差別。若要處理，方向是放開後把遠端游標移到畫面外。
- 測試頁：單檔 HTML，顯示每個指標事件的類型與座標，用來判斷遠端收到的是 `touch`、`mouse` 還是 `pen`；另顯示遠端瀏覽器的 `maxTouchPoints`。

### 雙指（捏合、旋轉）：擱置 [實測]

單指完整可用；雙指在 RDP 用戶端內部消失，暫不實作。已查證的事實：

| 環節 | 結果 |
|---|---|
| `InjectTouchInput` 兩指 | 全部成功，無失敗 |
| RDP 輸入視窗（`IHWindowClass`，以 `WH_GETMESSAGE` 鉤子觀察） | 兩指的按下、更新、放開都送達同一個視窗 |
| 視窗程序內看到的訊息 | 只有第一指；RDP 控制項以指標框架一次讀走兩指，其餘訊息不再單獨派送 |
| 遠端觸控裝置 | 新 session 的瀏覽器回報 `maxTouchPoints=5`，支援多點 |
| 遠端網頁實際收到 | 只有一個 id 的按下與放開，無移動，無第二個 id |

- 單指的送達延遲約 15 ms；兩指同框按下時，按下訊息要等約 330～400 ms，且座標不變的更新與停著不動的接觸點完全不送達（Windows 把座標沒變的更新壓住，第一次座標改變才一併送出）。
- 試過但無效：兩指對稱於游標、第一指固定在游標加第二指在旁邊、先按第一指再於後續框架加入第二指（第一指更新、第二指按下同框）、把宣告的最大接觸數從 2 提高到 10。
- **舊 session 的陷阱**：Child Session 在兩次連線之間會保留，遠端的虛擬觸控裝置與瀏覽器程序沿用舊的。舊瀏覽器曾回報 `maxTouchPoints=1`（快取值），登出 session 重新連線後才變成 5。以後測觸控裝置相關行為，先登出 session 再連線。
- 推測：卡在 `mstscax` 對多接觸點框架的處理，外部看不到。微軟的模擬器在 Child Session 內有 `Simulator.Service.exe`，很可能由 session 內的輔助程式直接呼叫觸控注入，不經 RDP 觸控通道。若日後要做雙指，方向是在 Child Session 內放輔助程式並建立跨 session 通訊。

## 本專案的外框與工具列

- **主視窗無邊框**（`WS_POPUP`、圓角），外形就是平板本身，按住外框任何地方可拖曳。
- **Windows 實體鍵**畫在外框上，按下送出左 Windows 鍵。放鍵的那一邊邊框較厚，其餘三邊等寬。旋轉時鍵順時針依序移到下、左、上、右邊，前鏡頭在對邊。
- **工具列是獨立的小視窗**，貼在外框右側（右側放不下改貼左側），跟著主視窗移動。擁有者是主視窗，所以不佔工作列、跟著最小化；點擊不取得焦點（`WS_EX_NOACTIVATE`）。
- 因為沒有標題列，工具列自帶「關閉」與「最小化」。其餘按鈕：置頂、單指觸控開關、旋轉、解析度、截圖、AI 操控、設定。
- 置頂同時套用到主視窗與工具列視窗。
- 截圖存成 PNG 到桌面，檔名為「前綴＋時間」，例如 `截圖 yyyy-MM-dd HH.mm.ss.png`；前綴依介面語言而定（英文為 `Screenshot`）。尺寸為工作階段解析度。剪貼簿未與遠端互通，所以不走剪貼簿。儲存失敗會跳出訊息，並刪除已寫了一半的檔案。
- **截圖限制**：內容取自 RDP 控制項「目前顯示」的像素（`PrintWindow`），再放大到工作階段解析度。視窗縮小顯示時（例如 2560×1440 縮到螢幕放得下），輸出尺寸正確但細節已經在縮小時丟失，不能拿來做像素層級的視覺驗證。控制項沒有提供原始畫面的介面。
- **觸控注入失敗**時自動退回滑鼠模式，按鈕同步熄滅；尚未連線或注入不可用時，觸控按鈕無法開啟。
- 在 session 內登出（中斷原因碼 2，`exDiscReasonRemoteByUser`）時，模擬器自動結束。
- **焦點 [實測]**：`SendKeys` 只送給有鍵盤焦點的 RDP 控制項。點外框只會讓主視窗取得焦點，Windows 鍵因此時靈時不靈；主視窗收到 `WM_SETFOCUS` 時要把焦點轉給控制項，按 Windows 鍵前也要再確保一次。
- 解析度清單與原版一致（見下節），預設為 10.6 吋 1366×768。

## 介面語言

- 支援 10 種語言：英文（預設與退路）、繁體中文、簡體中文、日文、韓文、西班牙文、法文、德文、巴西葡萄牙文、俄文。
- 依 `GetUserPreferredUILanguages` 的順序（Windows「語言」設定裡使用者排好的顯示語言）取第一個有支援的；都沒有就用英文。命令列 `--lang=<標籤>` 可覆蓋，供測試與截圖用。
- 中文看語言標籤：`Hant` 或地區為台灣、香港、澳門是繁體，其餘為簡體。葡萄牙文不分地區，一律用巴西葡萄牙文。
- 字串集中在 `Translations.cpp`，每種語言一張表。每個 `TextId` 在每張表必須恰好出現一次，漏寫或重複會在編譯期失敗；格式字串的佔位符數量各語言須一致。
- README 另有 9 份翻譯放在 `docs/readme/`。本文件僅有繁體中文。

## 自繪的提示與清單 [實測]

- 系統的提示控制項（`tooltips_class32`）外圈邊框是非用戶區、以系統色繪製，無法改色：`TTM_SETTIPBKCOLOR` 只改內部。試過關閉視覺樣式、移除 `WS_BORDER`、指定 DWM 邊框色、在 `TTN_SHOW` 裁切視窗，外圈都還在，所以提示（`TooltipWindow`）與解析度清單（`ListPopup`）都自行繪製，才能配合深色外觀。
- 沒有宣告通用控制項 v6 時系統載入 v5，`TTM_ADDTOOL` 會因 `TOOLINFO` 結構大小不符而失敗且不留任何錯誤；目前已不使用系統提示，但 manifest 仍宣告 v6，讓對話框與 ActiveX 承載的控制項套用視覺樣式。
- 提示在滑鼠停留約 0.5 秒後顯示，貼在按鈕右側、垂直置中，右側放不下改放左側（`PlaceBeside`）；不取得焦點，滑鼠穿透。
- 清單顯示時成為前景視窗並擷取滑鼠：點清單外、失去啟用或按 Esc 收起；支援方向鍵、Home、End、Enter。

## 圖示

- **介面圖示**（工具列、清單的勾選、設定視窗的關閉）全部自己用 GDI+ 的向量路徑畫（`IconPainter`），不靠任何圖示字型。畫在 24×24 的格子上，線寬與圓角以格子為單位，依大小與 DPI 縮放；逆時針旋轉是順時針的左右鏡射。原本用 Windows 11 的 `Segoe Fluent Icons`，但 Windows 10 沒有它（1809 只有舊的 `Segoe MDL2 Assets`，8.1 兩個都沒有），圖示會空白；自己畫之後不受各版字型差異與日後 Windows 改字型的影響 [實測：Windows 10 1809 上 12 顆工具列圖示都正確顯示]。
- `app.ico` 由 `tools/make-icon.ps1` 產生，含 16 到 256 七個尺寸，各尺寸分別繪製而非縮圖（小尺寸省略細節）。
- 構圖仿 Office 2013：左邊是帶透視的主色書皮與白色字母 D，右邊是白色平板，螢幕裡有觸控點與漣漪。只借鑑風格，不使用 Office 的標誌。
- 資源檔為 `DesktopSimulator.rc`，視窗類別的大小圖示在執行時從資源載入。

## 首次啟動的前置條件 [實測]

- 啟動時檢查兩項：Child Session 是否啟用（`WTSIsChildSessionsEnabled`）、遠端桌面是否允許連線（`fDenyTSConnections`）。
- **Home 版不看 `fDenyTSConnections`**：Win11 Home 上該值為 1、Child Session 啟用，照樣連得上；而 Home 的「設定」沒有遠端桌面開關，照樣檢查只會擋住使用者。以 `EditionID` 開頭為 `Core` 辨識 Home，其他版本維持檢查（Pro 的行為未驗證）。
- Child Session 未啟用時跳出確認對話框，按「啟用」才動手：先在本行程呼叫 `WTSEnableChildSessions`，權限不足（`ERROR_ACCESS_DENIED`）就以 `runas` 帶 `--enable-child-sessions` 重新啟動自己，由提升權限的那個行程完成後離開。UAC 按取消視為拒絕，不顯示錯誤。
- `OnLogonError` 也傳登入進度通知（負值），不全是錯誤。`-2`（`ARBITRATION_CODE_CONTINUE_LOGON`，「登入繼續進行」）連上既有的 Child Session 時每次都會收到，不能顯示成登入失敗，否則狀態文字會閃一下 [實測：事件順序 `OnConnected` → `OnLogonError -2` → 125 毫秒後 `OnLoginComplete`]。
- 在 Child Session 裡啟動模擬器會顯示說明後直接結束：內層只會連到自己所在的 session 而中斷。判斷與 SessionAgent 共用（`SessionGuard`：RDP 協定且用戶端名稱等於本機電腦名稱）。
- 對話框是自繪的深色版（`Dialog`）；設定是另一個自繪的獨立視窗（`SettingsWindow`），不阻擋主視窗，支援 Ctrl+C 複製全部文字。

## AI 操控 [實測]

目標：讓 AI 工具能在隔離的 Child Session 內截圖、點擊、輸入，電腦擁有者同時照常使用自己的桌面。傳統的電腦操控工具會搶走主機的滑鼠與鍵盤，這裡不會。

### 架構

```mermaid
flowchart LR
    AI["AI 工具"] -- "命令列" --> Ctl["sessionctl.exe"]
    Ctl -- "HTTP 127.0.0.1:47980<br/>Bearer token" --> Agent
    subgraph Child["Child Session"]
        Agent["SessionAgent.exe"] --> Desk["桌面<br/>截圖 · SendInput"]
    end
    Sim["DesktopSimulator.exe<br/>工具列「AI 操控」"] -. "安裝登入工作" .-> Agent
```

- **代理程式在 Child Session 內**，不是從外面遙控 RDP 視窗：送鍵需要焦點，外部遙控會跟擁有者搶。`SendInput` 的輸入佇列是每個工作階段各自一份，所以注入到 Child Session 不會碰到擁有者的實體滑鼠與鍵盤。
- Child Session 與主機是**同一個使用者帳號**：看得到同一份使用者設定檔與檔案，但看不到擁有者已登入的應用程式。
- 兩個執行檔內嵌在 `DesktopSimulator.exe`，安裝時才解到 `%LOCALAPPDATA%\DesktopSimulator\bin\`。位置固定，排程工作與外部的 AI 工具才有地方可指。內容不同時以「舊檔改名、新檔就位」替換，因為執行中的 exe 不能覆寫但可以改名。

### 安裝與設定視窗

- 工具列「AI 操控」與「設定」開啟同一個獨立的設定視窗（可拖曳、可捲動、可一直開著）：登入工作（已安裝／未安裝）、代理程式（執行中的 Session 編號，或未執行）、`sessionctl` 的完整路徑、AI 截圖傳送方式；按鈕為安裝或更新、移除、複製路徑、切換傳送方式。視窗重新被啟用與每次動作後都重讀實際狀態，「AI 操控」按鈕的亮燈跟著同步。內容由 `SettingsContent` 組成、`SettingsWindow` 只負責排版與繪製，之後新增設定類別只需補內容。
- 「代理程式」一列以實際連線 `/health` 判斷，不看設定檔：代理程式被強制結束時設定檔會留著。
- 安裝＝解出工具＋註冊工作排程器的「登入時」工作（`DesktopSimulatorSessionAgent`，互動式權杖、最低權限、不限執行時間）。不需要系統管理員權限。同樣的邏輯由 `sessionctl install／uninstall／status` 提供，兩邊共用 `Shared/AgentInstaller`。
- **為什麼不用啟動資料夾**：啟動資料夾由 Explorer 處理，Explorer 會等系統閒置才執行，新的 Child Session 登入兩分鐘後代理程式仍沒有啟動，連 `HKCU\Run` 的項目也沒跑 [實測]。工作排程器的登入觸發由登入事件直接驅動，與 Explorer 同一秒啟動 [實測]。
- 代理程式在登入後才啟動，所以安裝後要等 Child Session **下次登入**才生效；要立刻生效就在 session 內登出（`sessionctl logout`）再連線。
- **權限陷阱**：以管理員身分註冊的工作，一般權限的模擬器無法覆寫（`0x80070005`）。先用管理員視窗執行 `sessionctl install`、再從模擬器按「更新」會碰到。從零安裝與同一權限層級的更新不受影響 [實測]。

- **安裝或更新後重新登入**：代理程式只在登入時啟動，所以安裝或更新成功後，若已有 Child Session，會彈出確認：「登出並重新開啟」或「稍後」。確認後以 `WTSLogoffSession` 登出 Child Session（不強制，有程式不讓關時 Windows 會在 Session 內詢問，不遺失未存的資料），並用自己的路徑啟動新的模擬器。目前這個不自己關：Session 真正結束時它收到斷線事件，沿用「使用者在 Session 內登出就自行關閉」的路徑結束（從外面登出的斷線原因不一定相同，所以先通知主視窗「這次斷線就關閉」）。新程序帶 `--after-exit=<舊程序 pid>`，等舊程序結束（最多 60 秒）才開始，等於等 Session 真正結束，不會被單一實例檢查擋掉，也不會去接上一個還在登出的 Session [曾經的做法是自己關視窗並以特徵輪詢等 Session 消失，使用者實測會連上「正在登出」的 Session；登出進行中用戶端資訊會先消失，用特徵判斷會提早放行]。沒有 Child Session 時下次連線自然會啟動代理程式，不詢問。移除不詢問。

### 代理程式的安全

- 只監聽 `127.0.0.1`；每次啟動產生 32 位元組的隨機 token，以 `Authorization: Bearer` 驗證，常數時間比對。連線資訊（埠、token、Session 編號）寫在 `%LOCALAPPDATA%\DesktopSimulator\agent.json`。
- **只在 Child Session 內啟動**：正面辨識「RDP 協定，且用戶端名稱等於本機電腦名稱」（本機連本機才有的特徵）。不用「不是主控台就算」，因為使用者自己可能就是遠端連線進來工作，他的主 session 也不是主控台 [實測：主控台 session 與 SSH 的 session 0 都被擋下並寫入紀錄]。查不到任何一項就不啟動。
- 請求上限：標頭 8 KB、本文 64 KB、socket 逾時 5 秒、單執行緒處理。
- **邊界**：token 檔在使用者設定檔內，同帳號的任何程式都讀得到。防得住別的使用者與網路，防不住同帳號的惡意程式；這是 Child Session 同帳號的先天限制。
- 事件紀錄在 `agent.log`（超過 256 KB 輪替為 `.old`）。

### HTTP 介面

| 路徑 | 說明 |
|---|---|
| `GET /health` | `{"session","width","height"}` |
| `GET /screenshot` | PNG，擷取 Child Session 的桌面 |
| `POST /click?x=&y=[&button=left｜right｜middle][&count=1-3]` | 點擊，絕對座標（主螢幕像素）；`count=2` 是雙擊 |
| `POST /mouse?action=move&x=&y=` | 只移動游標 |
| `POST /mouse?action=down｜up[&x=&y=][&button=]` | 只按下或只放開；沒給座標就在目前位置，可自行組出手勢 |
| `POST /drag?x=&y=&to_x=&to_y=[&button=]` | 在起點按下、分 12 段移到終點、放開；中途失敗也會放開，避免按鍵卡住 |
| `POST /scroll?dy=[&dx=][&x=&y=]` | 滾輪，單位為一格（上限 100）；`dy` 正值往上、`dx` 正值往右；給了座標就先移過去，因為滾輪作用於游標下的視窗 |
| `GET /tree[?root=foreground｜desktop][&depth=0-30]` | UI Automation 控制項大綱（純文字，縮排表示階層）。預設讀前景視窗、深度 12；`desktop` 預設深度 2，列頂層視窗。每行 `類型 "名稱" id=… @(中心x,y) 寬x高`，可直接拿去 `click`；`disabled`、`focused`、`value="…"` 視狀態出現 |
| `POST /type` | 本文為 UTF-8 文字，以 Unicode 事件輸入，不受輸入法與鍵盤配置影響 |
| `POST /key?action=press｜down｜up&hold_ms=` | 本文為按鍵序列；`hold_ms` 最多 5000 |
| `POST /launch?file=[&args=][&dir=]` | 在 Child Session 內啟動程式或開啟檔案（`ShellExecuteEx`，與在檔案總管按兩下相同：exe、文件、`ms-settings:` 都行），不等程式結束，回 `{"ok":true,"pid":N,"job":J}`（交給既有程序處理的文件 pid 與 job 都是 0，沒有東西可追蹤）。`dir` 預設為檔案所在資料夾。參數值要百分比編碼（`Query::AddText`）。需要系統管理員權限的程式會跳 UAC，無法操作 |
| `GET /jobs` | AI 啟動的程式：`{"jobs":[{"id","pid","file","state":"running｜suspended｜exited","seconds"[,"exit_code"]}]}`。最多追蹤 64 筆，滿了丟掉最舊的已結束項目 |
| `POST /job/end?id=` | 結束該程式與它開的子行程（`TerminateJobObject`）；沒有這個編號回 404 |
| `POST /pause?on=1｜0` | 暫停：之後的請求（除 `/health`、`/activity` 與本節的煞車路由）一律回 423 與說明文字，並凍結所有追蹤中的程式；恢復時解凍。`/activity` 的 `paused` 回報目前狀態。**只給模擬器用**，`sessionctl` 與 MCP 沒有對應指令 |
| `POST /jobs/end` | 結束所有追蹤中的程式；同樣只給模擬器用，暫停中也能呼叫 |
| `POST /stop` | 先解凍所有程式（代理程式結束後沒人能解凍），再結束代理程式；下次 Child Session 登入時排程工作才會再帶起來。AI 啟動的程式不受影響 |
| `POST /logout[?force]` | 登出 Child Session；`force` 會關閉拒絕結束的程式 |

錯誤回 JSON `{"error":…}`：401（沒有或錯誤的 token）、404、400、413、423（使用者暫停中）、500。

### 按鍵語法

用鍵盤上沒有的字元當分隔，所以任何連按、同時按的組合都能無歧義地表達：

- `·`（U+00B7）：同時按下，例如 `CTRL·A`、`W·D`。
- 空白或 `→`（U+2192）：依序，例如 `CTRL·A CTRL·C`、`CTRL·V → CTRL·V`。
- 單一字元就是那個字元的按鍵（需要 Shift 時自動加上），具名按鍵有 `CTRL ALT SHIFT WIN ENTER ESC TAB SPACE BACKSPACE DELETE HOME END PGUP PGDN UP DOWN LEFT RIGHT F1`–`F12`。
- `down`、`up` 只接受單一步驟；`hold_ms` 按住不會連發（`SendInput` 只送一次按下）。步驟之間間隔 30 毫秒。

### sessionctl

```
info                       session 編號與解析度
shot <file.png>            截圖
click <x> <y> [--right|--middle] [--double]
mouse move <x> <y>
mouse down|up [<x> <y>] [--right|--middle]
drag <x1> <y1> <x2> <y2> [--right|--middle]
scroll <dy> [--dx <n>] [--at <x> <y>]
tree [--desktop] [--depth <n>]  控制項大綱
mcp                        以 stdio 提供 MCP 伺服器
type <text…>               輸入文字
key <keys> [--down|--up|--hold <ms>]
launch <file> [args…] [--dir <folder>]  在 Child Session 內啟動程式或開啟檔案
logout [--force]
install | uninstall | status
```

結束碼：0 成功、1 失敗（含代理程式回報的錯誤）、2 用法錯誤。

### MCP 伺服器與技能包

`sessionctl mcp` 以 stdio 提供 MCP 伺服器（每行一則 JSON-RPC），不另外多一個 exe：內嵌的 `sessionctl.exe` 本來就在 `%LOCALAPPDATA%\DesktopSimulator\bin`。使用者的設定步驟（Claude Code、Codex CLI、Gemini CLI）寫在 [ai-setup.md](ai-setup.md)。

- **工具**：`screenshot`（以影像內容回傳 PNG）、`ui_tree`、`click`、`mouse`、`drag`、`scroll`、`type_text`、`press_keys`、`session_info`、`launch_program`、`list_jobs`、`end_job`、`start_simulator`、`logout`，一一對應代理程式的 HTTP 路由；唯讀、一般操作、破壞性（`logout`）以 MCP 的 `annotations` 標示。
- **錯誤的處理**：引數不合法、連不上代理程式、代理程式回報錯誤，一律回 `isError` 的工具結果並附原因，不用協定層錯誤，模型才讀得到原因並自行修正。列舉型引數（按鍵、動作、根節點）只收事先列好的值，因為值會直接放進查詢字串。
- **通用提示詞放在 `initialize` 的 `instructions`**：所有支援它的用戶端都會把它放進模型的脈絡，所以三個平台共用同一份，不必各維護一套。技能包 `skills/desktop-simulator/SKILL.md` 只是補充的完整指南，也涵蓋沒接 MCP、改用 `sessionctl` 指令的情況。
- **為什麼一份技能包就夠**：Claude Code、Codex CLI、Gemini CLI 的技能都是 `SKILL.md`（`name` 與 `description` 的 frontmatter），沒有用到任何平台專屬的功能；差別只在放的資料夾（`~/.claude/skills`、`~/.codex/skills`、`~/.gemini/skills`）。
- **自製 JSON 解析器**（`Json.h/.cpp`）：只服務這一個協定，沒有引入外部函式庫；巢狀深度上限 64，代理對（`\uD83D\uDE00`）會合成一個碼點。
- **協定版本**：用戶端要求的版本在支援清單裡就照它回，否則回最新（2025-11-25）；工具在這些版本之間沒有差異。
- **截圖傳送方式（工具列「設定」）**：預設把 PNG 以 base64 放進回應的 `image` 內容，直接進入模型的視覺輸入。改成「存成檔案」時，PNG 存到 `%LOCALAPPDATA%\DesktopSimulator\screenshots`（檔名 `shot-日期-時間.png`，只留最近 20 張），回應只帶路徑，由用戶端自己開啟。
  - **為什麼有兩種**：兩種都能用，MCP 的 `image` 內容型別只有 base64、沒有「檔案路徑」型別，所以預設走前者，少一次工具呼叫，也不必處理暫存檔。模擬器與用戶端在同一台電腦、同一個帳號，檔案系統本來就互通，所以後者同樣可行。
  - **什麼時候改成檔案**：用戶端丟棄或無法顯示工具回應裡的圖片；用戶端拒收過大的回應（1366×768 的 PNG 約 2.5 MB、base64 後約 3 MB，更大的螢幕更大）；想把截圖留作測試紀錄。
  - **儲存**：`%LOCALAPPDATA%\DesktopSimulator\settings.ini` 的 `[ai] screenshot=inline｜file`。模擬器與 `sessionctl mcp` 是不同程序，所以存成檔案；每次截圖都重讀，設定視窗改了立刻生效，不必重啟 AI 工具。沒設定、讀不到或值不認得時一律用預設，設定壞掉不該讓截圖用不了。
  - `sessionctl shot <file>` 不受影響，本來就是存檔。 [實測：VM 上以真實代理程式手送 JSON-RPC 跑過 `initialize`、`session_info`、`screenshot`、`ui_tree`、`click`、錯誤路徑；再用 Claude Code（`claude -p --mcp-config`，SSH 轉發連到 VM 的代理程式）實際呼叫 `session_info`、`ui_tree`、`screenshot`，文字與影像內容都讀得正確。Codex CLI 試跑時撞到帳號用量上限，Gemini CLI 未安裝，這兩個尚未驗證]

### 暫停、結束與 AI 啟動的程式

**為什麼要追蹤程式**：只擋「新的操作」意義不大，因為 AI 已經丟出去的工作（編譯、測試、被除錯的程式）照樣在跑，那跟關掉視窗沒什麼差別。所以 `launch_program` 啟動的每個程式放進自己的 Job Object，代理程式記下編號、行程與開始時間，暫停才能真的讓它們停下來。

- **每個程式一個 Job Object**：子行程自動算在裡面，結束一個工作就整棵樹一起結束，凍結也不會漏掉子行程。放不進 Job Object 時（行程已在不允許巢狀的工作裡）退而只處理主行程。啟動後到放進 Job Object 之間產生的子行程不算在內，這個空窗極短。
- **凍結**：用 `NtSuspendProcess` / `NtResumeProcess`（沒有公開標頭，但自 Windows XP 起一直在 ntdll，工作管理員的「暫停」也用它）。以一個全域旗標防止重複凍結，連按暫停鈕不會把暫停次數疊加。被凍結的視窗會變成「沒有回應」，這是預期的。
- **暫停的範圍**：擋下所有走 `sessionctl` 與 MCP 的操作（回 423），並凍結 AI 啟動的程式；使用者自己開的程式、Child Session 本身都不動。暫停中 `/jobs` 也被擋，AI 看不到狀態，這是刻意的。
- **誠實的限度**：暫停與結束的路由和其他路由共用同一個 token，同帳號的程式讀得到，所以有 shell 的 AI 理論上能直接呼叫「恢復」。`sessionctl` 與 MCP 刻意不提供這些操作，擋得住守規矩的用戶端；要硬停就用「停止」，或關掉 Child Session。
- **三個動作的差別**：暫停是可恢復的凍結；設定視窗的「結束程式」殺掉 AI 啟動的全部程式；「停止」結束代理程式（先解凍所有程式，不會把它們留在凍結狀態）。登出 Child Session 才會關掉裡面所有程式，包括使用者自己開的。
- **全域熱鍵** Ctrl+Alt+P 以 `RegisterHotKey` 註冊，視窗縮小或焦點在別處也有效；按鈕的亮起以代理程式回報的 `paused` 為準，不做樂觀更新，所以一定是實況。
- **不做的事**：不擷取被啟動程式的輸出。AI 想要輸出時，請在引數裡把輸出導向檔案，或用截圖看畫面。伺服器一次只處理一個請求，所以也沒有「等程式結束」的參數，否則會卡住暫停鈕。
- **VM 實測**：每秒寫檔的程式，暫停後行數凍結、恢復後繼續、結束後停止；`cmd /c ping` 結束工作後子行程 `ping` 也消失；暫停中呼叫結束全部程式，兩個都死；暫停中呼叫停止，程式被解凍（行數繼續增加）且代理程式結束。

### 無頭啟動

`sessionctl start --minimized` 與 MCP 的 `start_simulator`（`minimized`）以 `STARTUPINFO` 的 `SW_SHOWMINNOACTIVE` 啟動模擬器，視窗最小化、不搶焦點，不用加命令列參數（`wWinMain` 收到的 `nCmdShow` 就是它）。代理程式已經在跑時 `start` 直接回「已在執行」，不會多開。

### 誰在操作的提示

AI 操作時，模擬器的螢幕區沿四邊出現光暈，頂端出現標章（標誌或通用圖示＋用戶端名稱＋「操作中」）；最後一次操作後約 2.5 秒淡出。設定視窗的「操作提示」可關閉，預設顯示。

- **名稱從哪來**：MCP 連線用 `initialize` 的 `clientInfo.name`，直接下 `sessionctl` 指令則是 `sessionctl`。`sessionctl` 以 `X-Client` 標頭帶給代理程式，代理程式記下「誰、什麼時候」，由 `GET /activity` 回報；模擬器的背景執行緒每 0.4 秒輪詢，狀態改變才通知畫面。名稱是用戶端自報、沒有驗證，只當顯示提示；代理程式只留可見字元並限制 64 位元組。
- **為什麼畫在模擬器上、不畫在 Child Session 裡**：疊加視窗是模擬器自己的點擊穿透視窗（擁有者是主視窗，跟著最小化），不在遠端桌面內，所以 AI 的截圖看不到，也不會擋住遠端的內容。
- **顏色與標誌**：光暈與標章邊框用各家主體色（Claude 橘、Codex 藍紫、Gemini 藍），認不得的用灰色。標誌放在 `assets/clients/`，授權與移除方式見 [TRADEMARKS.md](../TRADEMARKS.md)；三個 PNG 不齊時整組不編譯，退回通用圖示加名稱。
- `/health` 與 `/activity` 本身不算操作（模擬器一直在問）；其餘路由在請求開始與結束各記一次，長時間的操作做完時才不會顯得早就閒置。

### 連不上代理程式時的診斷

代理程式連不上時，`sessionctl` 與 MCP 不只回「連不上」：`DescribeAgentUnavailable`（`Shared/AgentDiagnosis`）先查出是哪一種情況，回給 AI 一段「發生什麼事、使用者要做什麼、別重試」的說明。AI 若只看到一句連不上，會當成暫時性故障反覆重試，使用者看起來就是軟體壞了在鬼打牆，但這些情況都要人處理。

- **怎麼查**：`WTSEnumerateSessions` 找出 Child Session（與代理程式的守門同一套特徵：RDP 協定且用戶端名稱等於本機電腦名稱），再查使用者名稱與連線狀態。一般權限就查得到 [實測：VM 上以非管理員帳號列出各 Session 的使用者、用戶端名稱、協定與狀態]。
- **情況與說明**：沒有 Child Session，請使用者開模擬器；Child Session 停在 Windows 登入畫面（使用者名稱是空的），請使用者在模擬器視窗內登入（密碼或 PIN）；Session 在但視窗沒連上；已登入但代理程式沒起來，請使用者登出 Child Session 再連（登入工作只在登入時觸發）；登入工作沒安裝，請使用者到設定安裝。
- **AI 自己啟動模擬器**：沒有 Child Session 且模擬器沒開（或 Session 在但視窗已關）時，說明改成建議呼叫 `start_simulator`（命令列 `sessionctl start`）。安裝 AI 控制時（`InstallAiAgent`）把模擬器自己也複製到工具資料夾 `bin\DesktopSimulator.exe`（與 `SessionAgent.exe`、`sessionctl.exe` 同處，`CopyOwnExecutable`）；已安裝時每次啟動再對齊一次（`RefreshAiInstall`：內容不同就換掉，執行中的檔案用改名挪開的方式替換），所以舊版使用者換了新版模擬器、執行一次，`bin` 裡的工具與模擬器就都是新的，不必再到設定視窗按更新。使用者自己那份放哪、搬不搬、刪不刪都不影響 AI，不必另外記路徑。沒安裝則什麼都不動。`StartSimulator`（`Shared/SimulatorLauncher`）開 sessionctl 旁邊的 `DesktopSimulator.exe`（`CreateProcess`），再每秒探測 `/health`，最多等 25 秒。等不到時用 `Origin::AfterStartAttempt` 重新診斷，這時不再建議啟動，避免 AI 在「連不上」與「去啟動」之間繞圈；真正要人的是輸入 Windows 密碼那一步。旁邊沒有模擬器（沒安裝 AI 控制）時請使用者開模擬器按安裝。沒有圖形介面也能安裝：`DesktopSimulator.exe --install-ai`（`RunHeadlessInstall`）不開視窗，做的事與設定視窗的安裝鍵相同，結果寫到被導向的標準輸出，結束碼 0 為成功；README 的提示詞靠它讓 AI 從下載 zip 一路自己裝完，只剩輸入密碼需要人。[實測：VM 上代理程式在跑時回報已就緒；隱藏 `agent.json` 後等滿 25 秒，回「登出 Child Session 再連線」而非再叫啟動]
- **代理程式比模擬器舊時提示重新登入**：模擬器啟動會自動換掉解出的工具（`RefreshAiInstall`），但 Child Session 裡已在跑的代理程式是舊檔，要登出再連線才會換。`/activity` 多回一個 `build`（代理程式啟動時對自己的 exe 算的 FNV-1a 指紋，`SessionAgent/BuildId`），模擬器對內嵌的那份算同一個指紋（`EmbeddedAgentBuildId`），不同或沒有這欄位（舊版代理程式）就詢問是否登出重開，沿用安裝後那個對話框（`ReloginOffer`，內文改為說明代理程式較舊）。指紋取自內容，不必手動遞增版本號。AI 正在操作時不問（登出會中斷它的工作），每次執行只問一次，選「稍後」就不再打擾。
- **唯一允許重試的情況**：Child Session 登入不到 30 秒，代理程式可能還在啟動，說明請 AI 等約 15 秒再試一次。
- 排程工作查詢失敗時不說「沒安裝」，只說代理程式沒起來並提到安裝，避免讓使用者白跑一趟。
- MCP 的 `instructions` 與技能包也寫了同樣的行為準則。

### 已知限制

- **`key` 送的是實體按鍵，受 session 的輸入法狀態影響**：中文輸入法下字母與標點會被收去組字，沒有直接進文字框。要輸入文字用 `type`；快捷鍵與功能鍵用 `key` [實測]。
- **單獨按 Shift 會切換輸入法**，這是 Windows 輸入法的行為。不要單獨送 `SHIFT`；`SHIFT --down` 之後緊接別的鍵沒有這個問題。
- 每個父工作階段只有一個 Child Session，代理程式固定使用埠 47980，所以同時只會有一個 [文件]。
- 內嵌再解出的 exe 可能被防毒軟體誤報；解出位置在使用者可寫的資料夾，同帳號的程式可以替換它，風險與啟動資料夾同級。
- 滑鼠座標超出螢幕、次數超過 3、滾輪超過 100 格都回 400。滑鼠操作實測過右鍵、拖曳桌面圖示、檔案總管滾輪（兩個方向）；中鍵與水平捲動未實測。
- **控制項大綱的取捨**：只列螢幕內的元素（螢幕外的點不到，捲動清單也會灌爆輸出）；單次上限 1500 個元素，超過在結尾註明；字串截 100 字、換行與引號改成空白與單引號，讓一行一個元素；密碼欄位不回傳內容。選擇文字大綱而不是 JSON，是因為它佔的脈絡少得多，AI 也讀得直接 [實測：記事本與檔案總管的控制項、座標與截圖相符]。
- **讀不到的**：以系統管理員執行的視窗（UIPI 擋下）、自繪而沒有暴露 UI Automation 的介面（記事本的自繪標題列按鈕就不在樹裡，要靠截圖加座標點）。
- 尚未做：以 Codex CLI、Gemini CLI 實際連線驗證；截圖縮放。

## Child Session 的保護設定 [實測]

兩項都在設定視窗的「Child Session」區段，預設為封鎖，存在 `settings.ini` 的 `[session]`（`shutdown`、`startup`，值為 `blocked`／`allowed`）。

- **關機與重新啟動**：Child Session 內按關機會關掉主機。模擬器每 3 秒掃描 Child Session 內可存取的行程，用 `AdjustTokenPrivileges` 移除 `SeShutdownPrivilege`，開始功能表的電源按鈕就只剩「中斷連線」。移除後行程衍生的子行程也繼承沒有該權限的權杖。允許後要等 Child Session 重新登入才生效。
  - 限制：UAC 提升的行程使用另一個權杖、SYSTEM 擁有的行程動不了，一般使用者權限的模擬器無法處理它們。
  - 補一道網：Child Session 登入完成後，模擬器用 `ShutdownBlockReasonCreate` 為自己的視窗登記「Child Session 仍開啟中」。不論誰發起關機，主機都會停在「有程式仍在使用中」的畫面，可以取消 [實測：登記成功，用 `ShutdownBlockReasonQuery` 讀回]。使用者自己關主機時也會看到這個畫面；封鎖設定為允許或連線中斷後會撤銷。強制關機（`/f`）不受阻擋。
- **開機啟動的程式**：Child Session 的 explorer 啟動後會執行 `Run`、啟動資料夾的項目，常常一次跑一大堆。Child Session 與真實桌面共用同一個 HKCU，所以只能「連線前設定、穩定後還原」：連線前把使用者層級項目停用，Child Session 登入完成 40 秒後（最多 10 分鐘）還原原值。
  - `Run` 與啟動資料夾：在 `HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\StartupApproved`（工作管理員「啟動」分頁寫的同一組旗標，一般使用者可寫）標成停用。
  - HKCU `RunOnce`：沒有停用旗標，連線期間把值移走，還原時放回，所以不會因為 Child Session 登入而白白用掉，下次真實桌面登入照樣執行。
  - 還原用的備份是 `%LOCALAPPDATA%\DesktopSimulator\startup-journal.ini`（原值與擁有者行程編號）。抑制開始時另外啟動一個隱形的看守行程（同一個執行檔加 `--restore-startup-after=<pid>`），模擬器不論怎麼結束（含當機、被強制結束）它都會補還原 [實測：強制結束後 4 秒內還原]；備份是別的行程留下的就不動，所以不會把新一輪連線套用的設定還原掉。模擬器每次啟動也會補還原一次。
  - 涵蓋：HKCU `Run`、HKCU `RunOnce`、使用者與所有使用者的啟動資料夾。
  - 不涵蓋：HKLM 的 `Run` 與 `RunOnce`（機器層級，旗標與值在 HKLM，需要系統管理員，實測在 Windows 8.1 仍會執行）；工作排程器的登入工作與市集應用程式的啟動工作（停用它們等於改動使用者真正的排程設定，風險大於好處，不碰）。
  - 不用 `DisableCurrentUserRun` 原則：`Policies` 機碼對一般使用者唯讀，寫不進去。
  - 已知：Windows 11 預覽版 26300 上，同一帳號的登入有時整段跳過 `Run` 與啟動資料夾（只執行 `RunOnce`），與模擬器版本無關，原因不明；因此抑制效果在 Windows 8.1 驗證。

## 連線失敗的自動重試 [實測]

登入前連線失敗（原因碼 516，服務或 Child Session 剛啟用時偶爾發生）會每 3 秒重試，最多 3 次，期間維持「連線中」；仍失敗才顯示錯誤與代碼。登入完成後的中斷不重試。實測：停掉 `TermService`、啟動模擬器、6 秒後把服務開回來，模擬器自己連上 Child Session。

## 生命週期

- 原版：模擬器是 VS 除錯的附屬品，**被除錯的 App 結束，模擬器就關閉** [實測]。
- 本專案：同一個登入工作階段只能有一個模擬器（`Local\DesktopSimulator.SingleInstance` 互斥物）：每個父工作階段只有一個 Child Session，第二個視窗只會把第一個擠掉。再次啟動時把既有視窗拉到前景（縮小則還原）後結束 [實測：不產生第二個行程]。
- 本專案：沒有被測 App，**關閉模擬器視窗才結束**。關閉時只中斷連線，**不登出** Child Session：session 內的程式與狀態會保留，下次連線接續使用。要完全重來得在 session 內登出（模擬器隨之自動結束）。是否改成關閉時登出尚未決定，登出會丟失 session 內未儲存的資料。

## 原版的限制與本專案的改進

| 項目 | 原版 | 本專案 |
|---|---|---|
| 啟動前提 | 需要密碼登入的工作階段。以 PIN 登入時報「需要您目前的認證」，鎖定再解鎖也無效，實測需以 `runas` 重新啟動 VS 才成功 [實測] | 同樣走 Child Session。目前的登入工作階段會跳出「您的認證無效」視窗 [實測]。原因未定：官方文件列出的自動登入例外有兩個，「以智慧卡登入父工作階段」與「**父工作階段登入於啟用 Child Session 之前**」[文件]；我們的時序與後者吻合，PIN 登入是否為原因則未證實 [推測] |
| 遠端桌面 | 需要啟用 | 同樣需要，啟動時偵測並提示 |
| 被測對象 | 必須由 VS 帶起 App | 獨立執行 |
| 架構 | WPF 外殼內嵌 RDP 控制項；遠端工作階段內另有一個服務程序 [實測] | C++ Win32 加 ATL 承載 `MsTscAx`，用 MSBuild 建置 |

## 待查

- 右上角計數器的意義。
- Windows 按鈕按下後的行為（開始畫面或桌面）。
- 定位對話框的欄位。
- 靶心圖示的外觀與渲染方式。
- **決定性測試**：Child Session 已啟用的前提下，登出再以 PIN 登入，不經 `runas` 直接執行，是否自動登入。成功代表問題出在啟用時序，PIN 與無密碼帳戶都不是障礙。
- 測試時須先關閉 VS 2013 模擬器：同一時間只允許一個作用中且已連線的 Child Session [文件]。
- 若上一項失敗，才需要 `CredUIPromptForWindowsCredentials`、`RestrictedLogon` 等後備方案。
- Child Session 的輸入語言目前是德文配置（螢幕小鍵盤 y／z 互換、有 ß ü ö ä），輸入中文前需決定是否同步本機配置。
- 旋轉時傳給 `UpdateSessionDisplaySettings` 的寬高是否須為旋轉後的值，規格未寫；目前傳旋轉後的寬高加方向角度，待實測。

## 已排除

- 關閉 CredSSP（NLA）來繞過認證：Child Session 強制要求 CredSSP，`Connect()` 直接回報 `E_INVALIDARG` [實測]。
- 關閉 `PromptForCredentials`：連線會停在「連線中」，沒有任何事件回報，使用者體驗比 Windows 認證視窗更差 [實測]。
- VS 2013 模擬器同樣使用 Child Session（接聽程式名稱相同），所以它的密碼限制與我們是同一關 [實測]。

## 分階段路線圖

1. **骨架**：外殼視窗，用 ATL 承載 RDP 控制項，連到 Child Session。
2. **螢幕**：解析度、DPI、旋轉、邊框與 Windows 按鈕（已完成）。
3. **觸控**：滑鼠模式、單指（已完成）；捏合、旋轉、靶心疊加層（擱置，原因見「雙指」一節）。以 `InjectTouchInput` 注入。
4. **工具列**：置頂、截圖、設定視窗（已完成；目前只有 AI 操控一類）；自訂解析度（未做）。
5. **選配**：模擬網路、模擬定位。
6. **發布**：README（含 9 種語言）、GitHub Actions 建置與 v0.1.0 Release 已完成。
7. **AI 操控**：代理程式、`sessionctl`、內嵌與設定視窗已完成；MCP 伺服器與技能包已完成（已用 Claude Code 驗證，Codex 與 Gemini 未驗證）；UI Automation 控制項大綱（`tree`）已完成；滑鼠右鍵、雙擊、按下／放開、拖曳、滾輪已完成。
