#pragma once

#include <string>

namespace simulator {

// 目前執行檔的完整路徑；失敗時回傳空字串（原因已由呼叫的 Win32 設為 last error）
std::wstring GetOwnExecutablePath();

}  // namespace simulator
