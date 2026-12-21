#pragma once

#include <windows.h>

#include <vector>

#include "SettingsWindow.h"

namespace simulator {

// 設定視窗的內容：每次呼叫都讀取目前的實際狀態（排程工作、代理程式、設定檔），不快取，
// 所以視窗永遠反映真實情況。owner 用來顯示錯誤訊息與存取剪貼簿
std::vector<SettingsSection> BuildSettingsSections(HWND owner);

}  // namespace simulator
