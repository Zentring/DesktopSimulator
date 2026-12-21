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

}  // namespace agent_client
