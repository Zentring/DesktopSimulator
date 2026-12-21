#include "AgentEndpoint.h"

#include <windows.h>

#include <shlobj.h>

#include <charconv>
#include <fstream>
#include <memory>
#include <sstream>
#include <string_view>

#include "AgentProtocol.h"

namespace agent_client {
namespace {

struct ShellStringDeleter {
    void operator()(wchar_t* text) const { CoTaskMemFree(text); }
};

bool ResolveConfigPath(std::wstring& path) {
    wchar_t* rawPath = nullptr;
    const HRESULT result = SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &rawPath);
    const std::unique_ptr<wchar_t, ShellStringDeleter> folder(rawPath);
    if (FAILED(result)) {
        return false;
    }
    path = std::wstring(folder.get()) + L"\\" + agent_protocol::kConfigFolderName + L"\\" + agent_protocol::kConfigFileName;
    return true;
}

}  // namespace

std::string_view FindJsonValue(std::string_view json, std::string_view key, bool quoted) {
    const std::string needle = "\"" + std::string(key) + "\":" + (quoted ? "\"" : "");
    const std::size_t start = json.find(needle);
    if (start == std::string_view::npos) {
        return {};
    }
    const std::string_view rest = json.substr(start + needle.size());
    const std::size_t end = rest.find_first_of(quoted ? "\"" : ",}");
    return rest.substr(0, end);
}

bool LoadAgentEndpoint(AgentEndpoint& endpoint, std::string& errorMessage) {
    std::wstring path;
    if (!ResolveConfigPath(path)) {
        errorMessage = "cannot locate the local application data folder";
        return false;
    }
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        errorMessage = "agent.json not found; connect the Child Session first so the agent starts";
        return false;
    }
    std::ostringstream content;
    content << file.rdbuf();
    const std::string json = content.str();

    const std::string_view portText = FindJsonValue(json, agent_protocol::kConfigPortKey, false);
    unsigned int port = 0;
    const auto [end, error] = std::from_chars(portText.data(), portText.data() + portText.size(), port);
    endpoint.token = std::string(FindJsonValue(json, agent_protocol::kConfigTokenKey, true));
    if (error != std::errc{} || port == 0 || port > 65535 || endpoint.token.empty()) {
        errorMessage = "agent.json is malformed; restart the agent by reconnecting the Child Session";
        return false;
    }
    endpoint.port = static_cast<unsigned short>(port);
    return true;
}

}  // namespace agent_client
