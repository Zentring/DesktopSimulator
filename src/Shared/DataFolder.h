#pragma once

#include <windows.h>

#include <string>

namespace app_data {

// %LOCALAPPDATA%\DesktopSimulator：代理程式的連線資訊、解出的工具、設定與截圖都放在這裡，
// 同一個使用者的模擬器、代理程式與 sessionctl 才找得到同一份。不記錄失敗，由呼叫端依自己的情境處理
HRESULT ResolveDataFolder(std::wstring& folder, bool createIfMissing);

}  // namespace app_data
