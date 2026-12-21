#pragma once

#include <windows.h>

#include <string>

// 註冊、移除、查詢「登入時啟動 SessionAgent」的排程工作。模擬器與 sessionctl 共用，
// 所以不依賴任何一邊的錯誤處理，只回傳 HRESULT，由呼叫端決定怎麼呈現。
// 呼叫前執行緒必須已初始化 COM
namespace agent_install {

// 在目前使用者每次登入工作階段時啟動 agentPath。已存在同名工作就更新。
// 沒有權限時回傳 E_ACCESSDENIED（HRESULT_FROM_WIN32(ERROR_ACCESS_DENIED)）
HRESULT InstallLogonTask(const std::wstring& agentPath);

// 移除工作。工作本來就不存在視為成功
HRESULT RemoveLogonTask();

HRESULT IsLogonTaskInstalled(bool& installed);

}  // namespace agent_install
