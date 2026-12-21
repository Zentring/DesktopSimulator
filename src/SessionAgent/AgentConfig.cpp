#include "AgentConfig.h"

#include <format>
#include <fstream>

#include "AgentProtocol.h"
#include "DataFolder.h"
#include "ErrorText.h"

namespace agent {
namespace {

using simulator::Traced;

}  // namespace

HRESULT ResolveConfigFolder(std::wstring& folder) {
    return Traced(app_data::ResolveDataFolder(folder, true), L"ResolveDataFolder");
}

HRESULT PublishAgentConfig(unsigned short port, const std::string& token, DWORD session) {
    std::wstring folder;
    HRESULT result = ResolveConfigFolder(folder);
    if (FAILED(result)) {
        return result;
    }
    const std::wstring finalPath = folder + L"\\" + agent_protocol::kConfigFileName;
    const std::wstring temporaryPath = finalPath + L".tmp";

    {
        std::ofstream file(temporaryPath, std::ios::binary | std::ios::trunc);
        file << std::format("{{\"{}\":{},\"{}\":\"{}\",\"{}\":{}}}", agent_protocol::kConfigPortKey, port,
                            agent_protocol::kConfigTokenKey, token, agent_protocol::kConfigSessionKey, session);
        if (!file.good()) {
            return Traced(E_FAIL, L"write agent config");
        }
    }
    if (!MoveFileExW(temporaryPath.c_str(), finalPath.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        return Traced(simulator::LastErrorAsHResult(), L"MoveFileEx(agent config)");
    }
    return S_OK;
}

}  // namespace agent
