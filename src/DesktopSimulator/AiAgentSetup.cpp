#include "AiAgentSetup.h"

#include "AgentInstaller.h"
#include "EmbeddedTools.h"
#include "ErrorText.h"

namespace simulator {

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

HRESULT RemoveAiAgent() {
    const HRESULT result = Traced(agent_install::RemoveLogonTask(), L"RemoveLogonTask");
    if (SUCCEEDED(result)) {
        // 檔案被執行中的代理程式佔用而刪不掉時留著，下次安裝會覆蓋；不影響移除的結果
        RemoveExtractedTools();
    }
    return result;
}

}  // namespace simulator
