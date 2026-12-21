#pragma once

#include <windows.h>

#include <optional>

namespace simulator {

struct AiAgentState {
    bool taskInstalled = false;
    // 代理程式所在的 Session 編號；沒在跑時為空值
    std::optional<int> runningSession;
};

// 登入時啟動 SessionAgent 的排程工作是否已安裝；查不到時視為未安裝，原因已記錄
bool IsAiAgentInstalled();

// 排程工作是否已安裝，以及代理程式是否真的在回應
AiAgentState ReadAiAgentState();

// 安裝或更新：解出內嵌的工具並註冊登入工作
HRESULT InstallAiAgent();

HRESULT RemoveAiAgent();

}  // namespace simulator
