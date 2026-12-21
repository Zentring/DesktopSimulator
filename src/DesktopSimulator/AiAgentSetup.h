#pragma once

#include <windows.h>

namespace simulator {

// 登入時啟動 SessionAgent 的排程工作是否已安裝；查不到時視為未安裝，原因已記錄
bool IsAiAgentInstalled();

// 安裝或更新：解出內嵌的工具並註冊登入工作
HRESULT InstallAiAgent();

HRESULT RemoveAiAgent();

}  // namespace simulator
