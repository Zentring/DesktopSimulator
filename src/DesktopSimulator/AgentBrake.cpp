#include "AgentBrake.h"

#include <string>
#include <thread>

#include "AgentClient.h"
#include "AgentProtocol.h"
#include "ErrorText.h"

namespace simulator {
namespace {

void PostToAgent(std::wstring pathAndQuery) {
    // 連不上代理程式（沒在跑）時沒有東西需要煞車，所以只記錄
    std::thread([pathAndQuery = std::move(pathAndQuery)] {
        agent_client::AgentReply reply;
        std::string error;
        if (!agent_client::CallAgent(L"POST", pathAndQuery, {}, reply, error)) {
            TraceFailure(L"CallAgent(brake)", E_FAIL);
        }
    }).detach();
}

std::wstring Widen(const char* ascii) {
    return std::wstring(ascii, ascii + std::char_traits<char>::length(ascii));
}

}  // namespace

void RequestAgentPause(bool paused) {
    PostToAgent(Widen(agent_protocol::kPausePath) + L"?" + Widen(agent_protocol::kPauseOnParameter) + (paused ? L"=1" : L"=0"));
}

void RequestEndAiPrograms() {
    PostToAgent(Widen(agent_protocol::kEndAllProgramsPath));
}

void RequestAgentStop() {
    PostToAgent(Widen(agent_protocol::kStopPath));
}

}  // namespace simulator
