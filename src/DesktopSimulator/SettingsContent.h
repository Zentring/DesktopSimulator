#pragma once

#include <windows.h>

#include <optional>
#include <vector>

#include "SettingsWindow.h"

namespace simulator {

// 設定視窗的內容：每次呼叫都讀取目前的實際狀態（排程工作、設定檔），不快取。
// 代理程式在哪個 Session 由呼叫端傳入（背景輪詢的結果）：連不上代理程式要等約兩秒，不能在 UI 執行緒上問。
// owner 用來顯示錯誤訊息與存取剪貼簿
std::vector<SettingsSection> BuildSettingsSections(HWND owner, std::optional<int> runningAgentSession);

}  // namespace simulator
