#pragma once

#include <windows.h>

namespace simulator {

// 登入時啟動 SessionAgent 的排程工作是否已安裝；查不到時視為未安裝，原因已記錄
bool IsAiAgentInstalled();

// 顯示 AI 操控面板：目前狀態，以及安裝、更新、移除、複製 sessionctl 路徑。
// 安裝與移除後面板會重新開啟顯示新狀態，直到使用者關閉
void ShowAiAgentPanel(HWND owner);

}  // namespace simulator
