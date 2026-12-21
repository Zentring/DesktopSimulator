#pragma once

namespace simulator {

inline constexpr wchar_t kStatusConnecting[] = L"連線中";
inline constexpr wchar_t kStatusNotConnected[] = L"未連線";

inline constexpr wchar_t kDisplayPresetFormat[] = L"{:g} 吋，{} × {}（{}，{}%）";

inline constexpr wchar_t kTooltipClose[] = L"關閉";
inline constexpr wchar_t kTooltipMinimize[] = L"最小化";
inline constexpr wchar_t kTooltipTopmost[] = L"置頂";
inline constexpr wchar_t kTooltipTouch[] = L"單指觸控";
inline constexpr wchar_t kTooltipRotateClockwise[] = L"順時針旋轉";
inline constexpr wchar_t kTooltipRotateCounterClockwise[] = L"逆時針旋轉";
inline constexpr wchar_t kTooltipResolution[] = L"解析度";
inline constexpr wchar_t kTooltipScreenshot[] = L"截圖";
inline constexpr wchar_t kScreenshotFileNamePrefix[] = L"截圖";
inline constexpr wchar_t kStatusDisconnectedFormat[] = L"已中斷（代碼 {}）";
inline constexpr wchar_t kStatusFatalErrorFormat[] = L"連線失敗（代碼 {}）";
inline constexpr wchar_t kStatusLogonErrorFormat[] = L"登入失敗（代碼 {}）";
inline constexpr wchar_t kStatusDetailSeparator[] = L"：";
inline constexpr wchar_t kStatusConnectFailedFormat[] = L"無法連線（{}，{}）";
inline constexpr wchar_t kStatusInitFailedFormat[] = L"初始化失敗（{}）";
inline constexpr wchar_t kResolutionChangeFailedFormat[] = L"無法變更解析度（{}），已維持原設定。";

inline constexpr wchar_t kStatusRemoteDesktopDisabled[] =
    L"遠端桌面未啟用。請到「設定 > 系統 > 遠端桌面」開啟。";
inline constexpr wchar_t kStatusChildSessionsDisabled[] =
    L"Child Session 未啟用。請以系統管理員啟用後重新登入。";
inline constexpr wchar_t kStatusPrerequisiteCheckFailed[] = L"無法檢查前置條件";

inline constexpr wchar_t kStartupFailureTitle[] = L"Desktop Simulator";
inline constexpr wchar_t kStartupFailureFormat[] = L"無法啟動（{}）";

}  // namespace simulator
