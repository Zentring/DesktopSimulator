#pragma once

#include <string>
#include <string_view>

namespace agent_client {

struct AgentEndpoint {
    unsigned short port = 0;
    std::string token;
};

// 代理程式寫的 JSON 是固定格式、值不含跳脫字元，所以不需要完整的解析器。
// 找不到鍵時回傳空字串；quoted 表示值是字串（有雙引號）
std::string_view FindJsonValue(std::string_view json, std::string_view key, bool quoted);

// 讀代理程式公開的 agent.json。失敗時 errorMessage 說明原因與處理方式
bool LoadAgentEndpoint(AgentEndpoint& endpoint, std::string& errorMessage);

}  // namespace agent_client
