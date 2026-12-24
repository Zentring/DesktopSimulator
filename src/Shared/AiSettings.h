#pragma once

#include <windows.h>

#include <string>

// AI 操控的使用者設定。模擬器的設定面板寫、`sessionctl mcp` 讀，兩邊是不同的程序，所以存成檔案；
// 每次呼叫都重新讀取，面板改了立刻生效，不需要重新啟動 AI 工具
namespace ai_settings {

// MCP 的 screenshot 工具怎麼把畫面交給 AI 工具
enum class ScreenshotDelivery {
    Inline,  // 影像內容直接放進回應（預設）
    File,    // 存成 PNG 檔，回應只帶路徑
};

// 沒設定、檔案讀不到或值不認得時都回傳預設值，因為設定壞掉不該讓截圖用不了
ScreenshotDelivery ReadScreenshotDelivery();
HRESULT WriteScreenshotDelivery(ScreenshotDelivery delivery);

// AI 操作時，模擬器是否顯示光暈與「誰在操作」的標章。預設顯示
bool ReadActivityOverlayEnabled();
HRESULT WriteActivityOverlayEnabled(bool enabled);

// 是否拿掉 Child Session 內的關機權限（見 SessionShutdownGuard）。預設拿掉，因為誤按會關掉整台主機。
// 這不是 AI 專屬的設定，只是和其他設定共用同一個檔案
bool ReadSessionShutdownBlocked();
HRESULT WriteSessionShutdownBlocked(bool blocked);

// 是否讓 Child Session 登入時不執行自動啟動的程式（見 StartupAppsSuppression）。預設不執行
bool ReadStartupAppsBlocked();
HRESULT WriteStartupAppsBlocked(bool blocked);

// 使用者上次套用的自訂解析度，格式由模擬器決定；沒設定時為空字串
std::wstring ReadCustomResolution();
HRESULT WriteCustomResolution(const std::wstring& value);

// 存成檔案時的截圖資料夾
HRESULT ResolveScreenshotFolder(std::wstring& folder, bool createIfMissing);

}  // namespace ai_settings
