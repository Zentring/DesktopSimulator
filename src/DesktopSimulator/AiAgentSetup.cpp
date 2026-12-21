#include "AiAgentSetup.h"

#include <charconv>
#include <optional>
#include <string>

#include "AgentClient.h"
#include "AgentEndpoint.h"
#include "AgentInstaller.h"
#include "AgentProtocol.h"
#include "EmbeddedTools.h"
#include "ErrorText.h"

namespace simulator {
namespace {

constexpr DWORD kHttpOk = 200;

// 以實際連線確認代理程式在不在跑，而不是只看設定檔：代理程式被強制結束時設定檔會留著
std::optional<int> QueryRunningAgentSession() {
    agent_client::AgentEndpoint endpoint;
    std::string error;
    if (!agent_client::LoadAgentEndpoint(endpoint, error)) {
        return std::nullopt;
    }
    const std::string path = agent_protocol::kHealthPath;
    agent_client::AgentReply reply;
    if (!agent_client::SendAgentRequest(endpoint, L"GET", std::wstring(path.begin(), path.end()), {}, reply, error) ||
        reply.status != kHttpOk) {
        return std::nullopt;
    }
    const std::string_view body(reply.body.data(), reply.body.size());
    const std::string_view text = agent_client::FindJsonValue(body, agent_protocol::kConfigSessionKey, false);
    int session = 0;
    const auto [end, parseError] = std::from_chars(text.data(), text.data() + text.size(), session);
    return parseError == std::errc{} ? std::optional<int>(session) : std::nullopt;
}

}  // namespace

bool IsAiAgentInstalled() {
    bool installed = false;
    const HRESULT result = agent_install::IsLogonTaskInstalled(installed);
    if (FAILED(result)) {
        TraceFailure(L"IsLogonTaskInstalled", result);
        return false;
    }
    return installed;
}

AiAgentState ReadAiAgentState() {
    return AiAgentState{IsAiAgentInstalled(), QueryRunningAgentSession()};
}

HRESULT InstallAiAgent() {
    ExtractedTools tools;
    HRESULT result = ExtractEmbeddedTools(tools);
    if (SUCCEEDED(result)) {
        result = Traced(agent_install::InstallLogonTask(tools.agentPath), L"InstallLogonTask");
    }
    return result;
}

HRESULT RemoveAiAgent() {
    const HRESULT result = Traced(agent_install::RemoveLogonTask(), L"RemoveLogonTask");
    if (SUCCEEDED(result)) {
        // 檔案被執行中的代理程式佔用而刪不掉時留著，下次安裝會覆蓋；不影響移除的結果
        RemoveExtractedTools();
    }
    return result;
}

}  // namespace simulator
