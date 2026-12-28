#pragma once

#include <windows.h>

#include <functional>
#include <optional>
#include <vector>

#include "ActivityMonitor.h"
#include "SettingsWindow.h"
#include "UpdateCheck.h"

namespace simulator {

// 設定視窗的內容：每次呼叫都讀取目前的實際狀態（排程工作、設定檔），不快取。
// 代理程式的狀態（在哪個 Session、是否暫停）由呼叫端傳入（背景輪詢的結果）：連不上代理程式要等約兩秒，不能在 UI 執行緒上問。
// owner 用來顯示錯誤訊息與存取剪貼簿；checkForUpdate 由「檢查更新」按鈕呼叫
std::vector<SettingsSection> BuildSettingsSections(HWND owner, const ActivityState& agent, const UpdateState& update,
                                                   std::function<void()> checkForUpdate);

}  // namespace simulator
