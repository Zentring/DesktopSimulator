#include "AgentConfig.h"

#include <shlobj.h>

#include <format>
#include <fstream>

#include "AgentProtocol.h"
#include "ErrorText.h"

namespace agent {
namespace {

using simulator::Traced;

struct ShellStringDeleter {
    void operator()(wchar_t* text) const { CoTaskMemFree(text); }
};


}  // namespace

HRESULT ResolveConfigFolder(std::wstring& folder) {
    wchar_t* rawPath = nullptr;
    const HRESULT result = SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &rawPath);
    const std::unique_ptr<wchar_t, ShellStringDeleter> path(rawPath);
    if (FAILED(result)) {
        return Traced(result, L"SHGetKnownFolderPath(LocalAppData)");
    }
    folder = std::wstring(path.get()) + L"\\" + agent_protocol::kConfigFolderName;
    if (!CreateDirectoryW(folder.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) {
        return Traced(simulator::LastErrorAsHResult(), L"CreateDirectory(config folder)");
    }
    return S_OK;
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
