#include "AiAgentSetup.h"

#include <objbase.h>

#include <format>
#include <string>

#include "AgentInstaller.h"
#include "AppConstants.h"
#include "EmbeddedTools.h"
#include "ErrorText.h"

namespace simulator {
namespace {

constexpr int kHeadlessInstallSucceeded = 0;
constexpr int kHeadlessInstallFailed = 1;

// 圖形子系統的程式沒有主控台；只有呼叫端把標準輸出導向（管線或檔案）時才有地方寫
void WriteToRedirectedOutput(const std::string& line) {
    const HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
    if (output == nullptr || output == INVALID_HANDLE_VALUE) {
        return;
    }
    const std::string text = line + "\n";
    DWORD written = 0;
    WriteFile(output, text.data(), static_cast<DWORD>(text.size()), &written, nullptr);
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

HRESULT InstallAiAgent() {
    ExtractedTools tools;
    HRESULT result = ExtractEmbeddedTools(tools);
    if (SUCCEEDED(result)) {
        result = Traced(agent_install::InstallLogonTask(tools.agentPath), L"InstallLogonTask");
    }
    return result;
}

void RefreshAiInstall() {
    if (!IsAiAgentInstalled()) {
        return;
    }
    // 失敗已由 Traced 記錄，不影響模擬器本身
    ExtractedTools tools;
    ExtractEmbeddedTools(tools);
}

HRESULT RemoveAiAgent() {
    const HRESULT result = Traced(agent_install::RemoveLogonTask(), L"RemoveLogonTask");
    if (SUCCEEDED(result)) {
        // 檔案被執行中的代理程式佔用而刪不掉時留著，下次安裝會覆蓋；不影響移除的結果
        RemoveExtractedTools();
    }
    return result;
}

bool IsHeadlessInstallRequested(std::wstring_view commandLine) {
    return commandLine.find(kInstallAiArgument) != std::wstring_view::npos;
}

int RunHeadlessInstall() {
    const HRESULT initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(initialized)) {
        WriteToRedirectedOutput("cannot initialize COM: " + std::format("0x{:08X}", static_cast<unsigned long>(initialized)));
        return kHeadlessInstallFailed;
    }
    const HRESULT result = InstallAiAgent();
    CoUninitialize();
    if (FAILED(result)) {
        const bool denied = result == HRESULT_FROM_WIN32(ERROR_ACCESS_DENIED);
        WriteToRedirectedOutput(std::format("cannot install AI control: 0x{:08X}{}", static_cast<unsigned long>(result),
                                            denied ? " (access denied)" : ""));
        return kHeadlessInstallFailed;
    }
    // 登入工作只在 Child Session 登入時觸發：已經登入的 Session 要登出再連線才會有代理程式
    WriteToRedirectedOutput("AI control installed. The agent starts when a Child Session signs in; a Child Session that is already "
                            "signed in needs to sign out and reconnect first.");
    return kHeadlessInstallSucceeded;
}

}  // namespace simulator
