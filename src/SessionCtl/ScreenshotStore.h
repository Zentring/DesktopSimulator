#pragma once

#include <windows.h>

#include <string>
#include <vector>

// 設定為「存成檔案」時，MCP 的 screenshot 把 PNG 存到這裡再回傳路徑。
// 只保留最近的幾張，避免長時間操作把磁碟塞滿
HRESULT SaveScreenshot(const std::vector<char>& png, std::wstring& savedPath);
