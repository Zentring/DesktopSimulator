#include "Relaunch.h"

#include <cwchar>
#include <string>

#include "AppConstants.h"
#include "ErrorText.h"

namespace simulator {

std::wstring OwnExecutablePath() {
    std::wstring path(MAX_PATH, L'\0');
    for (;;) {
        const DWORD length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
        if (length == 0) {
            return {};
        }
        if (length < path.size()) {
            path.resize(length);
            return path;
        }
        path.resize(path.size() * 2);  // 路徑被截斷時加大緩衝再取一次
    }
}

HRESULT LaunchSelfAfterExit() {
    const std::wstring executable = OwnExecutablePath();
    if (executable.empty()) {
        return Traced(LastErrorAsHResult(), L"GetModuleFileName");
    }
    std::wstring commandLine = L"\"" + executable + L"\" " + kAfterExitArgumentPrefix + std::to_wstring(GetCurrentProcessId());
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(executable.c_str(), commandLine.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &startup, &process)) {
        return Traced(LastErrorAsHResult(), L"CreateProcess(relaunch)");
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return S_OK;
}

std::optional<DWORD> ParseAfterExitArgument(std::wstring_view commandLine) {
    return ParseProcessIdArgument(commandLine, kAfterExitArgumentPrefix);
}

std::optional<DWORD> ParseProcessIdArgument(std::wstring_view commandLine, std::wstring_view prefix) {
    const std::size_t start = commandLine.rfind(prefix);
    if (start == std::wstring_view::npos) {
        return std::nullopt;
    }
    std::wstring_view digits = commandLine.substr(start + prefix.size());
    digits = digits.substr(0, digits.find_first_not_of(L"0123456789"));
    if (digits.empty()) {
        return std::nullopt;
    }
    const unsigned long processId = std::wcstoul(std::wstring(digits).c_str(), nullptr, 10);
    return processId == 0 ? std::nullopt : std::optional<DWORD>(static_cast<DWORD>(processId));
}

void WaitForPreviousInstance(DWORD previousProcessId) {
    const HANDLE process = OpenProcess(SYNCHRONIZE, FALSE, previousProcessId);
    if (process != nullptr) {
        if (WaitForSingleObject(process, kPreviousInstanceWaitMilliseconds) == WAIT_TIMEOUT) {
            TraceFailure(L"WaitForPreviousInstance", HRESULT_FROM_WIN32(WAIT_TIMEOUT));
        }
        CloseHandle(process);
    }
}

}  // namespace simulator
