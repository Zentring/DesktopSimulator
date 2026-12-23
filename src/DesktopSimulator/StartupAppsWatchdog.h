#pragma once

#include <windows.h>

#include <optional>
#include <string_view>

namespace simulator {

// 啟動一個隱形的看守行程（同一個執行檔加參數）：等目前的模擬器行程結束後，把停用中的啟動項目還原。
// 模擬器自己正常結束時會還原；這是為了當機或被強制結束的情況，否則停用旗標會一直留在真實桌面的設定裡
HRESULT LaunchStartupAppsWatchdog();

// 命令列帶有 --restore-startup-after=<pid> 時回傳要看守的模擬器行程編號
std::optional<DWORD> ParseWatchdogArgument(std::wstring_view commandLine);

// 看守行程的主體：等 watchedProcessId 結束，再補還原
int RunStartupAppsWatchdog(DWORD watchedProcessId);

}  // namespace simulator
