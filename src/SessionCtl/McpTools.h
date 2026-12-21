#pragma once

#include <string>
#include <vector>

#include "Json.h"

namespace mcp {

// 工具的執行結果。png 非空表示回傳的是畫面截圖（以影像內容回給用戶端），否則回傳 text
struct ToolOutput {
    bool isError = false;
    std::string text;
    std::vector<char> png;
};

// tools/list 的 tools 陣列
json::Value ListTools();

// 找不到工具、引數不合法都回報成 isError 的結果，不讓用戶端看到協定層錯誤，模型才讀得到原因並自行修正
ToolOutput CallTool(const std::string& name, const json::Value& arguments);

}  // namespace mcp
