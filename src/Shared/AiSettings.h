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

// 安裝 AI 控制時記下模擬器的路徑，之後 sessionctl 才找得到要啟動哪個程式；
// 沒記錄過（沒安裝，或設定檔被刪）時回傳空字串
std::wstring ReadSimulatorPath();
HRESULT WriteSimulatorPath(const std::wstring& path);
void ClearSimulatorPath();

// 存成檔案時的截圖資料夾
HRESULT ResolveScreenshotFolder(std::wstring& folder, bool createIfMissing);

}  // namespace ai_settings
