#include "BuildId.h"

#include <windows.h>

#include <fstream>
#include <iterator>
#include <vector>

#include "ContentHash.h"
#include "ErrorText.h"

namespace agent {
namespace {

std::string ComputeOwnBuildId() {
    std::wstring path(MAX_PATH, L'\0');
    path.resize(GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size())));
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        // 讀不到就回報空字串：模擬器會把它當成「不一致」而提議重新登入，頂多多問一次，不會漏掉真正的舊版
        simulator::TraceFailure(L"read own executable", simulator::LastErrorAsHResult());
        return {};
    }
    const std::vector<char> bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    return ContentFingerprint(bytes.data(), bytes.size());
}

}  // namespace

const std::string& OwnBuildId() {
    static const std::string buildId = ComputeOwnBuildId();
    return buildId;
}

}  // namespace agent
