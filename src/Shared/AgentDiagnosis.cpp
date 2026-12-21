#include "AgentDiagnosis.h"

#include <windows.h>
#include <objbase.h>
#include <wtsapi32.h>

#include <optional>

#include "AgentInstaller.h"
#include "AppConstants.h"
#include "SessionGuard.h"

namespace agent_client {
namespace {

// 剛登入的頭幾秒代理程式還在啟動，這時重試一次是合理的；超過這個時間還連不上就是真的沒起來
constexpr ULONGLONG kAgentStartupGraceSeconds = 30;

constexpr const char* kStopRetrying = kUserActionNeeded;

// 查不到時回傳空值：不能把「查詢失敗」說成「沒安裝」，那會讓 AI 與使用者白做一輪
std::optional<bool> QueryTaskInstalled() {
    // 呼叫端不一定初始化過 COM（命令列工具沒有）；已用別的模式初始化時（模擬器）沿用，不重複也不反初始化
    const HRESULT initResult = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    const bool ownsInitialization = SUCCEEDED(initResult);
    bool installed = false;
    const bool queried = (ownsInitialization || initResult == RPC_E_CHANGED_MODE) && SUCCEEDED(agent_install::IsLogonTaskInstalled(installed));
    if (ownsInitialization) {
        CoUninitialize();
    }
    return queried ? std::optional<bool>(installed) : std::nullopt;
}

std::string DescribeSignedInSession(const session_guard::ChildSessionInfo& session) {
    if (session.secondsSinceLogon < kAgentStartupGraceSeconds) {
        return "The Child Session signed in a moment ago and the agent is probably still starting. Wait about 15 seconds and try once more; "
               "if it still fails, tell the user.";
    }
    if (QueryTaskInstalled() == false) {
        return "AI control is not installed. Ask the user to open DesktopSimulator Settings and choose Install, then sign out of the Child "
               "Session and connect again." + std::string(kStopRetrying);
    }
    return "The Child Session is signed in but the agent is not running in it. The agent only starts at sign-in, so the user must sign out "
           "of the Child Session (not just close the window) and connect again. If AI control was never installed, they must first choose "
           "Install in DesktopSimulator Settings." + std::string(kStopRetrying);
}

// 模擬器開著卻沒有 Child Session：它在連線前通常會跳出 Windows 安全性的憑證視窗等使用者輸入密碼
// （儲存的認證失效時尤其如此），這時叫使用者「去開模擬器」只會讓人困惑
std::string DescribeNoChildSession(Origin origin) {
    if (IsSimulatorOpen()) {
        return "DesktopSimulator is open but has not connected to a Child Session yet. It is most likely showing a Windows Security "
               "window asking for the user's password. Ask the user to enter it there." + std::string(kStopRetrying);
    }
    if (origin == Origin::ToolCall) {
        // 啟動模擬器 AI 自己辦得到；真正需要使用者的只有之後的密碼，那一步由 start_simulator 的結果說明
        return "There is no Child Session and DesktopSimulator is not open. Call start_simulator (command line: sessionctl start) to open "
               "it. It may then need the user to type their Windows password; if it says so, tell the user and wait.";
    }
    return "DesktopSimulator was started but its window did not appear. Ask the user to open it." + std::string(kStopRetrying);
}

std::string DescribeChildSession(const session_guard::ChildSessionInfo& session, Origin origin) {
    if (!session.signedIn) {
        return "The Child Session is at the Windows sign-in screen, waiting for the user to sign in (password or PIN). Ask the user to sign "
               "in inside the DesktopSimulator window." + std::string(kStopRetrying);
    }
    if (session.state == WTSDisconnected) {
        if (origin == Origin::ToolCall && !IsSimulatorOpen()) {
            return "The Child Session exists but the DesktopSimulator window is closed. Call start_simulator (command line: sessionctl start) "
                   "to open it and reconnect. It may need the user to type their Windows password; if it says so, tell the user and wait.";
        }
        return "The Child Session exists but the DesktopSimulator window is not connected to it. Ask the user to open DesktopSimulator and "
               "connect." + std::string(kStopRetrying);
    }
    return DescribeSignedInSession(session);
}

}  // namespace

// 模擬器視窗開著，代表使用者（或 start_simulator）已經做了第一步，接下來卡在別處
bool IsSimulatorOpen() {
    return FindWindowW(simulator::kMainWindowClassName, nullptr) != nullptr;
}

std::string DescribeAgentUnavailable(const std::string& reason, Origin origin) {
    const std::optional<session_guard::ChildSessionInfo> session = session_guard::FindChildSession();
    const std::string diagnosis = session ? DescribeChildSession(*session, origin) : DescribeNoChildSession(origin);
    return reason + ". " + diagnosis;
}

}  // namespace agent_client
