#include "AiAgentSetup.h"

#include <charconv>
#include <optional>
#include <string>

#include "AgentClient.h"
#include "AgentEndpoint.h"
#include "AgentInstaller.h"
#include "AgentProtocol.h"
#include "AppConstants.h"
#include "Clipboard.h"
#include "Dialog.h"
#include "EmbeddedTools.h"
#include "ErrorText.h"
#include "Localization.h"

namespace simulator {
namespace {

constexpr DWORD kHttpOk = 200;

enum class PanelAction {
    Apply,  // 安裝或更新：解出工具並註冊登入工作
    Remove,
};

struct AgentStatus {
    bool taskInstalled = false;
    std::optional<int> runningSession;
};

void ShowFailure(HWND owner, HRESULT result) {
    const std::wstring text = FormatText(TextId::AiAgentFailedFormat, FormatHResult(result));
    MessageBoxW(owner, text.c_str(), kMainWindowTitle, MB_OK | MB_ICONWARNING);
}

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

AgentStatus ReadStatus() {
    return AgentStatus{IsAiAgentInstalled(), QueryRunningAgentSession()};
}

HRESULT Apply() {
    ExtractedTools tools;
    HRESULT result = ExtractEmbeddedTools(tools);
    if (SUCCEEDED(result)) {
        result = Traced(agent_install::InstallLogonTask(tools.agentPath), L"InstallLogonTask");
    }
    return result;
}

HRESULT Remove() {
    const HRESULT result = Traced(agent_install::RemoveLogonTask(), L"RemoveLogonTask");
    if (SUCCEEDED(result)) {
        // 檔案被執行中的代理程式佔用而刪不掉時留著，下次安裝會覆蓋；不影響移除的結果
        RemoveExtractedTools();
    }
    return result;
}

// 按鈕順序是約定：第 0 顆是安裝或更新，已安裝時第 1 顆是移除，最後一顆是關閉；其餘是不會關閉對話框的動作
DialogContent BuildPanel(HWND owner, const AgentStatus& status) {
    DialogContent panel;
    panel.heading = Text(TextId::TooltipAiAgent);
    panel.rows.push_back({Text(TextId::AiAgentRowTask),
                          Text(status.taskInstalled ? TextId::AiAgentInstalled : TextId::AiAgentNotInstalled)});
    panel.rows.push_back({Text(TextId::AiAgentRowAgent),
                          status.runningSession ? FormatText(TextId::AiAgentRunningFormat, *status.runningSession)
                                                : std::wstring(Text(TextId::AiAgentNotRunning))});

    const auto close = [] { return DialogButton{Text(TextId::DialogClose), false, nullptr}; };

    ExtractedTools tools;
    if (!status.taskInstalled) {
        panel.body = Text(TextId::AiAgentInstallBody);
        panel.buttons = {DialogButton{Text(TextId::AiAgentActionInstall), true, nullptr}, close()};
        return panel;
    }
    if (SUCCEEDED(ResolveToolPaths(tools))) {
        panel.rows.push_back({Text(TextId::AiAgentRowTools), tools.controlPath});
    }
    const std::wstring controlPath = tools.controlPath;
    panel.buttons = {DialogButton{Text(TextId::AiAgentActionUpdate), true, nullptr},
                     DialogButton{Text(TextId::AiAgentActionRemove), false, nullptr},
                     DialogButton{Text(TextId::AiAgentActionCopyPath), false,
                                  [owner, controlPath] { CopyTextToClipboard(owner, controlPath); }},
                     close()};
    return panel;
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

void ShowAiAgentPanel(HWND owner) {
    for (;;) {
        const AgentStatus status = ReadStatus();
        const DialogContent panel = BuildPanel(owner, status);
        const std::optional<std::size_t> pressed = ShowDialog(owner, panel);
        if (!pressed || *pressed == panel.buttons.size() - 1) {
            return;
        }
        const PanelAction action = (*pressed == 0) ? PanelAction::Apply : PanelAction::Remove;
        const HRESULT result = action == PanelAction::Apply ? Apply() : Remove();
        if (FAILED(result)) {
            ShowFailure(owner, result);
        }
    }
}

}  // namespace simulator
