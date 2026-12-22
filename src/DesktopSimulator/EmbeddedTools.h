#pragma once

#include <windows.h>

#include <string>

namespace simulator {

struct ExtractedTools {
    std::wstring agentPath;
    std::wstring controlPath;
};

// 把內嵌的 SessionAgent.exe 與 sessionctl.exe，以及正在執行的這份模擬器自己，放到固定資料夾，內容已相同就不動。
// 路徑固定，排程工作與外部的 AI 工具才有地方可指
HRESULT ExtractEmbeddedTools(ExtractedTools& tools);

// 解出工具的固定路徑，不論檔案是否存在
HRESULT ResolveToolPaths(ExtractedTools& tools);

// 內嵌的 SessionAgent.exe 的內容指紋，與代理程式自己回報的比對，就知道 Child Session 裡跑的是不是舊的
std::string EmbeddedAgentBuildId();

// 盡力刪除解出的檔案；仍被執行中的程式佔用的會留下，回傳是否全部刪除
bool RemoveExtractedTools();

}  // namespace simulator
