#include "AgentLog.h"

#include <windows.h>

#include <format>
#include <fstream>
#include <string>

#include "AgentConfig.h"
#include "AgentProtocol.h"

namespace agent {
namespace {

constexpr wchar_t kLogFileName[] = L"agent.log";
constexpr wchar_t kOldLogSuffix[] = L".old";
// 超過就換一份新的，記錄不會無限成長
constexpr ULONGLONG kMaxLogBytes = 256 * 1024;

void RotateIfTooLarge(const std::wstring& path) {
    WIN32_FILE_ATTRIBUTE_DATA attributes{};
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &attributes)) {
        return;
    }
    const ULONGLONG size = (static_cast<ULONGLONG>(attributes.nFileSizeHigh) << 32) | attributes.nFileSizeLow;
    if (size > kMaxLogBytes) {
        MoveFileExW(path.c_str(), (path + kOldLogSuffix).c_str(), MOVEFILE_REPLACE_EXISTING);
    }
}

std::string ToUtf8(std::wstring_view wide) {
    if (wide.empty()) {
        return {};
    }
    const int length = WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
    std::string utf8(static_cast<std::size_t>(length), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), utf8.data(), length, nullptr, nullptr);
    return utf8;
}

}  // namespace

void LogAgentEvent(std::wstring_view message) {
    std::wstring folder;
    if (FAILED(ResolveConfigFolder(folder))) {
        return;
    }
    const std::wstring path = folder + L"\\" + kLogFileName;
    RotateIfTooLarge(path);

    SYSTEMTIME now{};
    GetLocalTime(&now);
    const std::string line = std::format("{:04}-{:02}-{:02} {:02}:{:02}:{:02}.{:03} [pid {}] {}\n", now.wYear, now.wMonth, now.wDay,
                                         now.wHour, now.wMinute, now.wSecond, now.wMilliseconds, GetCurrentProcessId(), ToUtf8(message));
    std::ofstream file(path, std::ios::binary | std::ios::app);
    file << line;
}

}  // namespace agent
