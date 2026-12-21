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

// 之後每個請求都帶上這個用戶端名稱（X-Client 標頭），讓模擬器顯示誰在操作。沒設定就不帶
void SetClientName(std::string_view name);

// 對代理程式送一個請求並等回應。連不上時回傳 false，並在 errorMessage 說明
bool SendAgentRequest(const AgentEndpoint& endpoint, const wchar_t* method, const std::wstring& pathAndQuery,
                      std::string_view body, AgentReply& reply, std::string& errorMessage);

// 讀連線資訊、送請求、檢查狀態碼，一次做完。失敗（連不上，或代理程式回非 200）時回傳 false，
// errorMessage 是給人看的原因（代理程式回報的錯誤原文，或怎麼處理）。成功時 reply 是代理程式的回應
bool CallAgent(const wchar_t* method, const std::wstring& pathAndQuery, std::string_view body, AgentReply& reply,
               std::string& errorMessage);

// 代理程式現在答不答得出 /health。不做診斷、不產生說明，給輪詢用：等它起來的過程中連不上是預期的
bool ProbeAgent(AgentReply& reply);

}  // namespace agent_client
