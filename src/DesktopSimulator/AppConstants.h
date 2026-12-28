#pragma once

#include <windows.h>

#include <cstddef>

namespace simulator {

inline constexpr wchar_t kMainWindowClassName[] = L"DesktopSimulator.MainWindow";
inline constexpr wchar_t kMainWindowTitle[] = L"Desktop Simulator";
// Local\ 命名空間是每個登入工作階段各自一份，與「每個父工作階段只有一個 Child Session」的限制一致
inline constexpr wchar_t kSingleInstanceMutexName[] = L"Local\\DesktopSimulator.SingleInstance";
inline constexpr wchar_t kToolbarWindowClassName[] = L"DesktopSimulator.Toolbar";
inline constexpr wchar_t kTooltipWindowClassName[] = L"DesktopSimulator.Tooltip";
inline constexpr wchar_t kListWindowClassName[] = L"DesktopSimulator.List";
inline constexpr wchar_t kDialogWindowClassName[] = L"DesktopSimulator.Dialog";
inline constexpr wchar_t kSettingsWindowClassName[] = L"DesktopSimulator.Settings";
// 設定視窗通知主視窗：已發起登出並啟動接手的新模擬器，下一次斷線就該關閉
inline constexpr unsigned int kRelaunchPendingMessage = 0x8000 + 3;  // WM_APP + 3
inline constexpr wchar_t kActivityGlowClassName[] = L"DesktopSimulator.ActivityGlow";
inline constexpr wchar_t kActivityBadgeClassName[] = L"DesktopSimulator.ActivityBadge";

// 代理程式最近一次操作距今不到這麼久，就視為「正在操作」；AI 兩次動作之間通常有思考的空檔，
// 不留這段緩衝，光暈會在每個動作之間閃爍
inline constexpr unsigned long long kActivityHoldMilliseconds = 2500;
inline constexpr unsigned long kActivityPollMilliseconds = 400;

// 登出 Child Session 後由新的模擬器接手：新程序帶這個參數，等舊程序結束才開始。
// 舊程序是在 Session 真正結束、收到斷線事件後才自己關閉的，所以等它結束就等於等 Session 結束
inline constexpr wchar_t kAfterExitArgumentPrefix[] = L"--after-exit=";
// 登出可能要一陣子（程式要先關閉），所以等得久一點；逾時就放行，由單一實例檢查把舊視窗帶到前景
inline constexpr unsigned long kPreviousInstanceWaitMilliseconds = 60000;

// 不開視窗、直接安裝 AI 控制後結束。給 AI 工具用：使用者只把提示詞貼給它、手上連模擬器都沒有時，
// 它下載解壓後就能自己完成安裝，不必等人去按設定視窗裡的按鈕
inline constexpr wchar_t kInstallAiArgument[] = L"--install-ai";

// GetKeyState 回傳值的最高位元：按鍵目前是否按住
inline constexpr SHORT kKeyDownMask = static_cast<SHORT>(0x8000);

// 滑鼠停在按鈕上多久之後顯示提示
inline constexpr UINT kTooltipDelayMilliseconds = 500;

// RDP 協定要求桌面寬度為偶數，以此遮罩清掉最低位元
inline constexpr int kEvenWidthMask = ~1;

inline constexpr int kRotationStepDegrees = 90;
inline constexpr int kFullTurnDegrees = 360;

inline constexpr double kMillimetersPerInch = 25.4;

// 視窗等比例縮小的下限，避免工作區異常小時縮到看不見
inline constexpr double kMinFitScale = 0.25;

// 使用者可選的視窗縮放比例（模擬畫面不變，只改視窗大小）；另有「符合螢幕」＝放得下的最大值，不放大
inline constexpr double kZoomLevels[] = {1.0, 0.75, 0.5};

// RDP 規格只接受 100、140、180；模擬器不模擬裝置縮放，固定 100
inline constexpr unsigned kRdpDeviceScalePercent = 100;

// 觸控注入：單指，接觸面積以接觸點為中心的小方塊表示
inline constexpr UINT32 kMaxTouchContacts = 1;
inline constexpr UINT32 kSingleContactPointerId = 0;
inline constexpr int kTouchContactHalfSizePixels = 2;
// POINTER_TOUCH_INFO 的壓力範圍是 0 到 1024，512 為文件的預設值
inline constexpr UINT32 kTouchPressure = 512;
// ERROR_NOT_READY 代表上一個 frame 還沒處理完，要重送同一個 frame
inline constexpr int kInjectRetryCount = 5;
inline constexpr DWORD kInjectRetryDelayMilliseconds = 1;
inline constexpr UINT32 kTouchOrientationDegrees = 90;

// 系統把觸控升級成滑鼠訊息時，會在 ExtraInfo 留下這個簽章，用來和真滑鼠區分
inline constexpr LPARAM kMouseExtraInfoSignatureMask = 0xFFFFFF00;
inline constexpr LPARAM kMouseExtraInfoTouchSignature = 0xFF515700;

inline constexpr wchar_t kScreenshotFileExtension[] = L".png";

// 全域逃生熱鍵：關閉觸控模式。以 RegisterHotKey 註冊，在按鍵送進遠端畫面之前就會處理
// 雙指手勢：距離與靶心以工作階段像素、DIP 為單位
inline constexpr double kGestureInitialDistancePixels = 200;
inline constexpr double kPinchPixelsPerNotch = 24;
inline constexpr double kPinchMinDistancePixels = 40;
inline constexpr double kPinchMaxDistancePixels = 1600;
inline constexpr double kRotateDegreesPerNotch = 8;
// 注入的接觸點約半秒沒更新就會被系統取消，按住不動時要定期原地更新
inline constexpr DWORD kContactKeepAliveMilliseconds = 100;
inline constexpr int kGestureTargetDips = 40;
inline constexpr BYTE kGestureTargetBackdropAlpha = 110;

inline constexpr int kDisableTouchHotkeyId = 1;
inline constexpr UINT kDisableTouchHotkeyModifiers = MOD_CONTROL | MOD_ALT | MOD_NOREPEAT;
inline constexpr UINT kDisableTouchHotkeyKey = 'T';

// 全域熱鍵：暫停或恢復 AI 操作。視窗縮小或焦點在別處時也要能立刻踩煞車
inline constexpr int kPauseAiHotkeyId = 2;

// 週期性把新啟動的行程也納入關機防護；explorer 或開始功能表重啟後會是新的行程
inline constexpr UINT_PTR kShutdownGuardTimerId = 3;
inline constexpr UINT kShutdownGuardIntervalMilliseconds = 3000;

// 連線前暫時停用自動啟動程式（見 StartupAppsSuppression）。登入完成後要多等一段時間，因為 explorer 在
// 登入後約 3 到 5 秒才開始執行啟動項目，開機啟動項目多的電腦會更慢；上限是怕登入一直沒完成而永遠不還原
inline constexpr UINT_PTR kStartupRestoreTimerId = 4;
inline constexpr UINT kStartupSettleMilliseconds = 40000;
inline constexpr UINT kStartupSuppressionLimitMilliseconds = 600000;

// 自動啟動項目與工作管理員「啟動」分頁用的停用旗標（HKCU，一般使用者可寫）
inline constexpr wchar_t kRunKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
inline constexpr wchar_t kRunKeyWow64[] = L"Software\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\Run";
inline constexpr wchar_t kStartupApprovedRunKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run";
inline constexpr wchar_t kStartupApprovedRun32Key[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run32";
inline constexpr wchar_t kStartupApprovedFolderKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\StartupFolder";
// 停用旗標固定 12 個位元組：4 個位元組的狀態 + 8 個位元組的停用時間
inline constexpr DWORD kStartupApprovalValueBytes = 12;
// RunOnce 項目只在下次登入執行一次；連線期間先移走、還原時放回去，所以不會因為 Child Session 登入而白白用掉
inline constexpr wchar_t kRunOnceKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\RunOnce";
// 備份檔一個值的十六進位字串可能很長（名稱與資料）；GetPrivateProfileString 的單一值上限就是 32767 個字元，
// 超過的項目不納入抑制，免得還原時讀到被截斷的資料
inline constexpr DWORD kJournalHexBufferChars = 32767;
// 抑制開始時啟動的看守行程：等模擬器結束（含當機、被強制結束）後補還原，否則停用旗標會一直留在真實桌面的 HKCU
inline constexpr wchar_t kRestoreStartupArgumentPrefix[] = L"--restore-startup-after=";
inline constexpr UINT kPauseAiHotkeyModifiers = MOD_CONTROL | MOD_ALT | MOD_NOREPEAT;
inline constexpr UINT kPauseAiHotkeyKey = 'P';

// IMsTscAxEvents::OnDisconnected 的原因碼：使用者在遠端 session 內登出或中斷（exDiscReasonRemoteByUser）
inline constexpr long kDisconnectReasonRemoteByUser = 2;
// 連線沒建立起來（服務剛啟動、Child Session 剛啟用時偶爾發生）。登入前遇到就重試幾次，再顯示錯誤
inline constexpr long kDisconnectReasonConnectionFailed = 516;
inline constexpr UINT_PTR kConnectRetryTimerId = 5;
inline constexpr UINT_PTR kContactKeepAliveTimerId = 6;
inline constexpr UINT kConnectRetryDelayMilliseconds = 3000;
inline constexpr int kConnectRetryLimit = 3;
// OnLogonError 也用來傳登入進度通知（負值），不是錯誤。-2 是 ARBITRATION_CODE_CONTINUE_LOGON：
// 登入繼續進行，連上既有的 Child Session 時每次都會收到
inline constexpr long kLogonNotificationContinueLogon = -2;

// RDP 控制項內部負責接收輸入的視窗類別，連線之後才會出現
inline constexpr wchar_t kRdpInputWindowClassName[] = L"IHWindowClass";
inline constexpr int kWindowClassNameCapacity = 256;

// 傳給 IMsRdpClientNonScriptable::SendKeys 的按鍵資料：掃描碼，擴充鍵再加 0x100
inline constexpr long kScanCodeExtendedBit = 0x100;
inline constexpr long kScanCodeLeftWindows = 0x5B;

// mstscax.dll 的 MsRdpClient10NotSafeForScripting 類別識別碼（Windows 8.1 起就有註冊，見 RdpHost 的介面說明）
inline constexpr wchar_t kRdpClientClsid[] = L"{8b918b82-7985-4c24-89df-c33ad2bbfbcd}";

inline constexpr wchar_t kChildSessionServer[] = L"localhost";
inline constexpr wchar_t kConnectToChildSessionProperty[] = L"ConnectToChildSession";
inline constexpr wchar_t kIgnoreServerMouseMovesProperty[] = L"IgnoreServerGeneratedMouseMoves";

// KeyboardHookMode：1 表示 Win 鍵、Alt+Tab 等系統組合鍵一律交給遠端。
// 預設 2 只在全螢幕時轉送，視窗模式下這些鍵會被主機自己處理
inline constexpr long kKeyboardHookModeRemote = 1;

// 保留完整視覺效果：只開啟字型平滑與桌面合成，不設任何 TS_PERF_DISABLE_* 旗標
// 數值同 SDK 的 TS_PERF_ENABLE_* 與 CONNECTION_TYPE_LAN；本標頭也給不含 RDP 標頭的專案使用
inline constexpr long kPerformanceEnableFontSmoothing = 0x80;
inline constexpr long kPerformanceEnableDesktopComposition = 0x100;
inline constexpr long kSessionPerformanceFlags =
    kPerformanceEnableFontSmoothing | kPerformanceEnableDesktopComposition;
inline constexpr unsigned int kConnectionTypeLan = 6;

// IMsTscAx::get_Connected 在已連線時回傳的值
inline constexpr short kRdpConnectedState = 1;

inline constexpr wchar_t kTerminalServerRegistryKey[] =
    L"SYSTEM\\CurrentControlSet\\Control\\Terminal Server";
inline constexpr wchar_t kDenyConnectionsValueName[] = L"fDenyTSConnections";

// Home 版以 EditionID 開頭為 Core 辨識（Core、CoreN、CoreSingleLanguage 等）
inline constexpr wchar_t kWindowsVersionRegistryKey[] = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion";
inline constexpr wchar_t kEditionIdValueName[] = L"EditionID";
inline constexpr wchar_t kHomeEditionIdPrefix[] = L"Core";

// 啟用 Child Session 需要系統管理員權限，由自身以這個旗標提升權限重新啟動來完成
inline constexpr wchar_t kEnableChildSessionsArgument[] = L"--enable-child-sessions";
inline constexpr wchar_t kElevationVerb[] = L"runas";

// 版本號由建置時的 /p:AppVersion 帶入（CI 取自 v* 標籤）；本機建置沒帶，值是空字串
#define SIMULATOR_STRINGIZE(...) L"" #__VA_ARGS__
#define SIMULATOR_WIDE_STRING(...) SIMULATOR_STRINGIZE(__VA_ARGS__)
inline constexpr wchar_t kAppVersion[] = SIMULATOR_WIDE_STRING(APP_VERSION);
inline constexpr wchar_t kLatestReleaseUrl[] = L"https://github.com/zentring/DesktopSimulator/releases/latest";

// 檢查更新：查的是與 kLatestReleaseUrl 同一頁
inline constexpr wchar_t kReleasesHost[] = L"github.com";
inline constexpr wchar_t kLatestReleasePath[] = L"/zentring/DesktopSimulator/releases/latest";
inline constexpr wchar_t kUpdateUserAgent[] = L"DesktopSimulator";
inline constexpr std::size_t kRedirectTargetCapacity = 512;

inline constexpr int kExitSuccess = 0;
inline constexpr int kExitFailure = 1;

}  // namespace simulator
