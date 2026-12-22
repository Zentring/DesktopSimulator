#include <windows.h>

#include <objbase.h>
#include <wtsapi32.h>

#include <format>
#include <string>

#include "AgentConfig.h"
#include "AgentLog.h"
#include "BuildId.h"
#include "AgentConstants.h"
#include "AgentProtocol.h"
#include "AuthToken.h"
#include "ErrorText.h"
#include "HttpServer.h"
#include "Routes.h"
#include "SessionGuard.h"

namespace {

DWORD CurrentSession() {
    DWORD session = 0;
    ProcessIdToSessionId(GetCurrentProcessId(), &session);
    return session;
}

// 先公開設定檔再開始監聽：客戶端讀到設定檔時，埠一定已經準備好或馬上會好
HRESULT ServeRequests() {
    std::string token;
    HRESULT result = agent::GenerateToken(token);
    if (FAILED(result)) {
        return result;
    }
    result = agent::PublishAgentConfig(agent_protocol::kDefaultPort, token, CurrentSession());
    if (FAILED(result)) {
        return result;
    }
    return agent::RunHttpServer(agent_protocol::kDefaultPort,
                                [&token](const agent::HttpRequest& request) { return agent::RouteRequest(request, token); });
}

}  // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    agent::OwnBuildId();  // 趁檔案還在原處先算好，見 BuildId.h
    agent::LogAgentEvent(std::format(L"start: session {}, console session {}", CurrentSession(), WTSGetActiveConsoleSessionId()));
    if (!session_guard::IsRunningInChildSession()) {
        // 在使用者自己的桌面上不是失敗，是刻意不做事
        agent::LogAgentEvent(L"skipped: this session is not a Child Session");
        return agent::kExitSuccess;
    }

    const HRESULT comResult = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (FAILED(comResult)) {
        simulator::TraceFailure(L"CoInitializeEx", comResult);
        agent::LogAgentEvent(std::format(L"CoInitializeEx failed: {}", simulator::FormatHResult(comResult)));
        return agent::kExitFailure;
    }
    const HRESULT serverResult = ServeRequests();
    CoUninitialize();
    agent::LogAgentEvent(std::format(L"stopped: {} ({})", simulator::FormatHResult(serverResult), simulator::LastFailedOperation()));
    return SUCCEEDED(serverResult) ? agent::kExitSuccess : agent::kExitFailure;
}
