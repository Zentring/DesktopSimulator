#include "DataFolder.h"

#include <shlobj.h>

#include <memory>

#include "AgentProtocol.h"

namespace app_data {
namespace {

struct ShellStringDeleter {
    void operator()(wchar_t* text) const { CoTaskMemFree(text); }
};

}  // namespace

HRESULT ResolveDataFolder(std::wstring& folder, bool createIfMissing) {
    wchar_t* rawPath = nullptr;
    const HRESULT result = SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &rawPath);
    const std::unique_ptr<wchar_t, ShellStringDeleter> localAppData(rawPath);
    if (FAILED(result)) {
        return result;
    }
    folder = std::wstring(localAppData.get()) + L"\\" + agent_protocol::kConfigFolderName;
    if (createIfMissing && !CreateDirectoryW(folder.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    return S_OK;
}

}  // namespace app_data
