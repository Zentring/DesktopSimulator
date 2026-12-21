#pragma once

#include <windows.h>

#include <string>
#include <string_view>
#include <vector>

#include "AgentEndpoint.h"

namespace agent_client {

struct AgentReply {
    DWORD status = 0;
    std::vector<char> body;
};

// 對代理程式送一個請求並等回應。連不上時回傳 false，並在 errorMessage 說明
bool SendAgentRequest(const AgentEndpoint& endpoint, const wchar_t* method, const std::wstring& pathAndQuery,
                      std::string_view body, AgentReply& reply, std::string& errorMessage);

// 讀連線資訊、送請求、檢查狀態碼，一次做完。失敗（連不上，或代理程式回非 200）時回傳 false，
// errorMessage 是給人看的原因（代理程式回報的錯誤原文，或怎麼處理）。成功時 reply 是代理程式的回應
bool CallAgent(const wchar_t* method, const std::wstring& pathAndQuery, std::string_view body, AgentReply& reply,
               std::string& errorMessage);

}  // namespace agent_client
