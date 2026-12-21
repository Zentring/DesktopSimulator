#pragma once

#include <windows.h>

#include <string>

namespace agent {

enum class TreeRoot { Foreground, Desktop };

struct TreeOptions {
    TreeRoot root = TreeRoot::Foreground;
    int maxDepth = 0;
};

// 前景視窗要看到控制項，桌面則只需要頂層視窗清單，所以預設深度不同
int DefaultTreeDepth(TreeRoot root);

// 以 UI Automation 讀這個工作階段的控制項，輸出成縮排的文字大綱（UTF-8），每行一個元素，
// 帶有可直接拿去 click 的中心座標。大綱比 JSON 省得多，AI 讀起來也直接。
// 深度超出範圍回 E_INVALIDARG；沒有前景視窗回 HRESULT_FROM_WIN32(ERROR_NOT_FOUND)。
// 以系統管理員執行的視窗讀不到內容（UIPI）
HRESULT DescribeUiTree(const TreeOptions& options, std::string& outline);

}  // namespace agent
