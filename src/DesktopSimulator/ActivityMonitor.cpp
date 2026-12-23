#include "ActivityMonitor.h"

#include <atomic>
#include <cstdint>
#include <chrono>
#include <charconv>
#include <cstring>
#include <mutex>
#include <string_view>
#include <thread>

#include "AgentClient.h"
#include "AgentEndpoint.h"
#include "AgentProtocol.h"
#include "AppConstants.h"
#include "ErrorText.h"

namespace simulator {

struct ActivityMonitor::Shared {
    std::atomic<bool> stopRequested{false};
    mutable std::mutex lock;
    ActivityState latest;
};

namespace {

constexpr DWORD kHttpOk = 200;
constexpr DWORD kHttpNotFound = 404;

// 把 /activity 的回應轉成狀態；格式不符就當作沒有操作
ActivityState ParseActivity(const agent_client::AgentReply& reply) {
    const std::string_view body(reply.body.data(), reply.body.size());
    const std::string_view client = agent_client::FindJsonValue(body, agent_protocol::kActivityClientKey, true);
    const std::string_view idleText = agent_client::FindJsonValue(body, agent_protocol::kActivityIdleKey, false);
    const std::string_view sessionText = agent_client::FindJsonValue(body, agent_protocol::kConfigSessionKey, false);
    int session = 0;
    const auto [sessionEnd, sessionError] = std::from_chars(sessionText.data(), sessionText.data() + sessionText.size(), session);
    ActivityState state;
    state.paused = agent_client::FindJsonValue(body, agent_protocol::kActivityPausedKey, false) == "true";
    state.agentBuild = std::string(agent_client::FindJsonValue(body, agent_protocol::kActivityBuildKey, true));
    if (sessionError == std::errc{}) {
        state.runningSession = session;
    }
    std::uint64_t idleMilliseconds = 0;
    const auto [idleEnd, idleError] = std::from_chars(idleText.data(), idleText.data() + idleText.size(), idleMilliseconds);
    if (idleError == std::errc{} && !client.empty()) {
        state.active = idleMilliseconds < kActivityHoldMilliseconds;
        state.client = std::string(client);
    }
    return state;
}

bool Get(const agent_client::AgentEndpoint& endpoint, const char* path, agent_client::AgentReply& reply) {
    std::string error;
    return agent_client::SendAgentRequest(endpoint, L"GET", std::wstring(path, path + std::strlen(path)), {}, reply, error);
}

ActivityState QueryActivity() {
    agent_client::AgentEndpoint endpoint;
    std::string error;
    if (!agent_client::LoadAgentEndpoint(endpoint, error)) {
        return ActivityState{};  // 代理程式沒在跑
    }
    agent_client::AgentReply reply;
    if (!Get(endpoint, agent_protocol::kActivityPath, reply)) {
        return ActivityState{};
    }
    if (reply.status == kHttpNotFound) {
        // 舊版代理程式沒有 /activity；至少用 /health 確認它在跑，只是看不出誰在操作
        if (!Get(endpoint, agent_protocol::kHealthPath, reply) || reply.status != kHttpOk) {
            return ActivityState{};
        }
        return ParseActivity(reply);
    }
    return reply.status == kHttpOk ? ParseActivity(reply) : ActivityState{};
}

void PollLoop(const std::shared_ptr<ActivityMonitor::Shared>& shared, HWND notifyWindow, UINT notifyMessage);

}  // namespace

ActivityMonitor::~ActivityMonitor() {
    Stop();
}

void ActivityMonitor::Start(HWND notifyWindow, UINT notifyMessage) {
    if (m_shared) {
        return;
    }
    m_shared = std::make_shared<Shared>();
    // 執行緒可能正卡在等代理程式回應，所以不 join：它握有自己的 shared_ptr，醒來看到停止旗標就結束
    std::thread([shared = m_shared, notifyWindow, notifyMessage] { PollLoop(shared, notifyWindow, notifyMessage); }).detach();
}

void ActivityMonitor::Stop() {
    if (m_shared) {
        m_shared->stopRequested = true;
        m_shared.reset();
    }
}

ActivityState ActivityMonitor::Latest() const {
    if (!m_shared) {
        return ActivityState{};
    }
    const std::lock_guard<std::mutex> guard(m_shared->lock);
    return m_shared->latest;
}

namespace {

void PollLoop(const std::shared_ptr<ActivityMonitor::Shared>& shared, HWND notifyWindow, UINT notifyMessage) {
    while (!shared->stopRequested) {
        const ActivityState state = QueryActivity();
        bool changed = false;
        {
            const std::lock_guard<std::mutex> guard(shared->lock);
            changed = !(state == shared->latest);
            shared->latest = state;
        }
        if (changed && !shared->stopRequested && !PostMessageW(notifyWindow, notifyMessage, 0, 0)) {
            TraceFailure(L"PostMessage(activity)", LastErrorAsHResult());
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(kActivityPollMilliseconds));
    }
}

}  // namespace

}  // namespace simulator
