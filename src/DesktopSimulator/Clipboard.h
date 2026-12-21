#pragma once

#include <windows.h>

#include <string>

namespace simulator {

// 把文字放進剪貼簿；失敗時原因已記錄，回傳 false
bool CopyTextToClipboard(HWND owner, const std::wstring& text);

}  // namespace simulator
