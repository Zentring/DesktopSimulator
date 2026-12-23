#include "SimulatorLauncher.h"

#include <windows.h>

#include <format>

#include "AgentClient.h"
#include "AgentDiagnosis.h"
#include "AgentProtocol.h"
#include "ErrorText.h"

namespace agent_client {
namespace {

// 連線過程包含 RDP 建立 Child Session 與登入，實測要十幾秒；再久通常是卡在要使用者輸入密碼，繼續等沒有意義
constexpr ULONGLONG kStartWaitMilliseconds = 25000;
constexpr DWORD kProbeIntervalMilliseconds = 1000;

bool FileExists(const std::wstring& path) {
    const DWORD attributes = GetFileAttributesW(path.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

// 安裝時模擬器把自己複製到 sessionctl 旁邊，所以開旁邊那份就好，不必另外記路徑
std::wstring SimulatorBesideThisProgram() {
    std::wstring path(MAX_PATH, L'\0');
    path.resize(GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size())));
    const std::size_t separator = path.find_last_of(L"\\/");
    return (separator == std::wstring::npos ? std::wstring{} : path.substr(0, separator + 1)) + agent_protocol::kSimulatorExecutableName;
}

std::wstring FolderOf(const std::wstring& path) {
    const std::size_t separator = path.find_last_of(L"\\/");
    return separator == std::wstring::npos ? std::wstring{} : path.substr(0, separator);
}

HRESULT LaunchSimulator(const std::wstring& path, bool minimized) {
    std::wstring commandLine = L"\"" + path + L"\"";
    const std::wstring folder = FolderOf(path);
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    if (minimized) {
        // 模擬器的 wWinMain 收到的 nCmdShow 就是這個值，不需要另外的命令列參數
        startup.dwFlags = STARTF_USESHOWWINDOW;
        startup.wShowWindow = SW_SHOWMINNOACTIVE;
    }
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(path.c_str(), commandLine.data(), nullptr, nullptr, FALSE, 0, nullptr, folder.empty() ? nullptr : folder.c_str(),
                        &startup, &process)) {
        return simulator::Traced(simulator::LastErrorAsHResult(), L"CreateProcess(simulator)");
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return S_OK;
}

std::string BodyText(const AgentReply& reply) {
    return std::string(reply.body.begin(), reply.body.end());
}

// 還沒開的話先開；回傳 false 時 outcome 已填好原因
bool EnsureSimulatorOpen(StartOutcome& outcome, bool minimized) {
    if (IsSimulatorOpen()) {
        return true;
    }
    const std::wstring path = SimulatorBesideThisProgram();
    if (path.empty() || !FileExists(path)) {
        outcome.message =
            std::string("DesktopSimulator is not open and AI control is not installed (sessionctl has no simulator beside it). Ask the user to open "
                        "DesktopSimulator, choose the robot icon on the toolbar, then Install.") + kUserActionNeeded;
        return false;
    }
    const HRESULT launched = LaunchSimulator(path, minimized);
    if (FAILED(launched)) {
        outcome.message = std::format("Cannot start DesktopSimulator (0x{:08X}).", static_cast<unsigned long>(launched)) + kUserActionNeeded;
        return false;
    }
    return true;
}

}  // namespace

StartOutcome StartSimulator(bool minimized) {
    StartOutcome outcome;
    AgentReply reply;
    if (ProbeAgent(reply)) {
        outcome.ready = true;
        outcome.message = "The agent is already running. " + BodyText(reply);
        return outcome;
    }
    if (!EnsureSimulatorOpen(outcome, minimized)) {
        return outcome;
    }

    const ULONGLONG deadline = GetTickCount64() + kStartWaitMilliseconds;
    while (GetTickCount64() < deadline) {
        if (ProbeAgent(reply)) {
            outcome.ready = true;
            outcome.message = "DesktopSimulator is connected and the agent is ready. " + BodyText(reply);
            return outcome;
        }
        Sleep(kProbeIntervalMilliseconds);
    }
    outcome.message = DescribeAgentUnavailable("The agent did not come up within 25 seconds", Origin::AfterStartAttempt);
    return outcome;
}

}  // namespace agent_client
