#pragma once

#include <windows.h>

#include <optional>
#include <string>
#include <string_view>

namespace simulator {

// 目前執行檔的完整路徑；取不到時回傳空字串
std::wstring OwnExecutablePath();

// 命令列中 <prefix><pid> 形式的參數，回傳 pid；沒有或格式不對時回傳 nullopt
std::optional<DWORD> ParseProcessIdArgument(std::wstring_view commandLine, std::wstring_view prefix);

// 以自己的路徑啟動新的模擬器，並請它等這個程序結束後才開始。呼叫後應該盡快關閉目前的視窗
HRESULT LaunchSelfAfterExit();

// 命令列帶有 --after-exit=<pid> 時回傳舊程序的 pid
std::optional<DWORD> ParseAfterExitArgument(std::wstring_view commandLine);

// 等舊程序結束。舊程序是 Session 真正結束後才自己關閉的，所以這樣就不會去接上一個還在登出的 Session。
// 等不到就放行：寧可照常啟動，也不要讓使用者打不開
void WaitForPreviousInstance(DWORD previousProcessId);

}  // namespace simulator
