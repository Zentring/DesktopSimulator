#include "GestureSender.h"

#include <chrono>
#include <condition_variable>
#include <deque>
#include <format>
#include <mutex>
#include <string>
#include <thread>

#include "AgentClient.h"
#include "AgentEndpoint.h"
#include "AgentProtocol.h"
#include "AppConstants.h"
#include "ErrorText.h"

namespace simulator {
namespace {

constexpr DWORD kHttpOk = 200;

enum class Phase { Down, Move, Up };

struct Command {
    Phase phase;
    FingerPair fingers;
};

const char* ActionOf(Phase phase) {
    switch (phase) {
        case Phase::Down:
            return agent_protocol::kMouseActionDown;
        case Phase::Move:
            return agent_protocol::kMouseActionMove;
        case Phase::Up:
            break;
    }
    return agent_protocol::kMouseActionUp;
}

bool Send(const Command& command) {
    agent_client::AgentEndpoint endpoint;
    std::string error;
    if (!agent_client::LoadAgentEndpoint(endpoint, error)) {
        return false;
    }
    const std::string path =
        std::format("{}?{}={}&{}={}&{}={}&{}={}&{}={}", agent_protocol::kTouchPath,
                    agent_protocol::kMouseActionParameter, ActionOf(command.phase), agent_protocol::kPointXParameter,
                    command.fingers.first.x, agent_protocol::kPointYParameter, command.fingers.first.y,
                    agent_protocol::kSecondPointXParameter, command.fingers.second.x,
                    agent_protocol::kSecondPointYParameter, command.fingers.second.y);
    agent_client::AgentReply reply;
    return agent_client::SendAgentRequest(endpoint, L"POST", std::wstring(path.begin(), path.end()), {}, reply, error) &&
           reply.status == kHttpOk;
}

}  // namespace

struct GestureSender::Shared {
    std::mutex lock;
    std::condition_variable wake;
    std::deque<Command> pending;
    FingerPair held{};
    bool pressed = false;
    bool stopRequested = false;
};

namespace {

// 取下一個要送的指令；按住中而沒有新指令時補一個原地的 Move。回傳 false 代表該結束了
bool TakeCommand(GestureSender::Shared& shared, Command& command) {
    std::unique_lock guard(shared.lock);
    const auto hasWork = [&shared] { return shared.stopRequested || !shared.pending.empty(); };
    while (!hasWork()) {
        if (!shared.pressed) {
            shared.wake.wait(guard);
        } else if (!shared.wake.wait_for(guard, std::chrono::milliseconds(kContactKeepAliveMilliseconds), hasWork)) {
            command = {Phase::Move, shared.held};
            return true;
        }
    }
    if (shared.pending.empty()) {
        return false;
    }
    command = shared.pending.front();
    shared.pending.pop_front();
    return true;
}

void SendLoop(const std::shared_ptr<GestureSender::Shared>& shared, HWND notifyWindow, UINT notifyMessage) {
    Command command{};
    while (TakeCommand(*shared, command)) {
        if (Send(command)) {
            continue;
        }
        TraceFailure(L"agent /touch", E_FAIL);
        {
            const std::lock_guard guard(shared->lock);
            shared->pending.clear();
            shared->pressed = false;
        }
        if (!PostMessageW(notifyWindow, notifyMessage, 0, 0)) {
            TraceFailure(L"PostMessage(gesture)", LastErrorAsHResult());
        }
    }
}

}  // namespace

GestureSender::~GestureSender() {
    if (!m_shared) {
        return;
    }
    {
        const std::lock_guard guard(m_shared->lock);
        m_shared->stopRequested = true;
    }
    m_shared->wake.notify_one();
}

void GestureSender::Start(HWND notifyWindow, UINT notifyMessage) {
    if (m_shared) {
        return;
    }
    m_shared = std::make_shared<Shared>();
    // 執行緒可能正在等代理程式回應，所以不 join：它握有自己的 shared_ptr，送完看到停止旗標就結束
    std::thread([shared = m_shared, notifyWindow, notifyMessage] { SendLoop(shared, notifyWindow, notifyMessage); })
        .detach();
}

void GestureSender::Press(const FingerPair& fingers) {
    if (!m_shared) {
        return;
    }
    {
        const std::lock_guard guard(m_shared->lock);
        m_shared->pressed = true;
        m_shared->held = fingers;
        m_shared->pending.push_back({Phase::Down, fingers});
    }
    m_shared->wake.notify_one();
}

void GestureSender::Move(const FingerPair& fingers) {
    if (!m_shared) {
        return;
    }
    {
        const std::lock_guard guard(m_shared->lock);
        if (!m_shared->pressed) {
            return;
        }
        m_shared->held = fingers;
        // 代理程式跟不上時只保留最新的位置，手勢才不會越拖越落後
        if (!m_shared->pending.empty() && m_shared->pending.back().phase == Phase::Move) {
            m_shared->pending.back().fingers = fingers;
        } else {
            m_shared->pending.push_back({Phase::Move, fingers});
        }
    }
    m_shared->wake.notify_one();
}

void GestureSender::Release() {
    if (!m_shared) {
        return;
    }
    {
        const std::lock_guard guard(m_shared->lock);
        if (!m_shared->pressed) {
            return;
        }
        m_shared->pressed = false;
        // 放開的座標必須等於上一次更新的座標，否則注入失敗
        m_shared->pending.push_back({Phase::Up, m_shared->held});
    }
    m_shared->wake.notify_one();
}

}  // namespace simulator
