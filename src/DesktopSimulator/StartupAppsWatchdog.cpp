#include "StartupAppsWatchdog.h"

#include <string>

#include "AppConstants.h"
#include "ErrorText.h"
#include "Relaunch.h"
#include "StartupAppsSuppression.h"

namespace simulator {

HRESULT LaunchStartupAppsWatchdog() {
    const std::wstring executable = OwnExecutablePath();
    if (executable.empty()) {
        return Traced(LastErrorAsHResult(), L"GetModuleFileName");
    }
    std::wstring commandLine =
        L"\"" + executable + L"\" " + kRestoreStartupArgumentPrefix + std::to_wstring(GetCurrentProcessId());
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    // 不繼承控制代碼、不開視窗；之後與模擬器沒有關聯，模擬器被結束它也不會跟著結束
    if (!CreateProcessW(executable.c_str(), commandLine.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr,
                        &startup, &process)) {
        return Traced(LastErrorAsHResult(), L"CreateProcess(startup watchdog)");
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return S_OK;
}

std::optional<DWORD> ParseWatchdogArgument(std::wstring_view commandLine) {
    return ParseProcessIdArgument(commandLine, kRestoreStartupArgumentPrefix);
}

int RunStartupAppsWatchdog(DWORD watchedProcessId) {
    const HANDLE watched = OpenProcess(SYNCHRONIZE, FALSE, watchedProcessId);
    if (watched != nullptr) {
        WaitForSingleObject(watched, INFINITE);
        CloseHandle(watched);
    }
    // 開不了代表行程已經不在了，同樣補還原
    EndStartupAppsSuppressionOwnedBy(watchedProcessId);
    return kExitSuccess;
}

}  // namespace simulator
