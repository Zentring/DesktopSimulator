#include "ChildSessionSetup.h"

#include <shellapi.h>
#include <wtsapi32.h>

#include "AppConstants.h"
#include "ConfirmDialog.h"
#include "ErrorText.h"
#include "Localization.h"
#include "Prerequisites.h"

namespace simulator {
namespace {

constexpr int kElevatedSetupSucceeded = 0;
constexpr int kElevatedSetupFailed = 1;

HRESULT EnableChildSessionsInThisProcess() {
    if (!WTSEnableChildSessions(TRUE)) {
        return Traced(LastErrorAsHResult(), L"WTSEnableChildSessions");
    }
    return S_OK;
}

std::wstring GetOwnExecutablePath() {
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
        path.resize(path.size() * 2);
    }
}

// 使用者在 UAC 提示按取消時回傳 ERROR_CANCELLED，呼叫端視為拒絕而不是錯誤
HRESULT EnableChildSessionsElevated() {
    const std::wstring executable = GetOwnExecutablePath();
    if (executable.empty()) {
        return Traced(LastErrorAsHResult(), L"GetModuleFileName");
    }

    SHELLEXECUTEINFOW request{};
    request.cbSize = sizeof(request);
    request.fMask = SEE_MASK_NOCLOSEPROCESS;
    request.lpVerb = kElevationVerb;
    request.lpFile = executable.c_str();
    request.lpParameters = kEnableChildSessionsArgument;
    request.nShow = SW_HIDE;
    if (!ShellExecuteExW(&request)) {
        return HRESULT_FROM_WIN32(GetLastError());
    }

    WaitForSingleObject(request.hProcess, INFINITE);
    DWORD exitCode = kElevatedSetupFailed;
    const BOOL gotExitCode = GetExitCodeProcess(request.hProcess, &exitCode);
    CloseHandle(request.hProcess);
    if (!gotExitCode) {
        return Traced(LastErrorAsHResult(), L"GetExitCodeProcess");
    }
    return exitCode == kElevatedSetupSucceeded ? S_OK : Traced(E_FAIL, L"elevated Child Session setup");
}

}  // namespace

SetupResult OfferChildSessionSetup(HWND owner) {
    const ConfirmDialogContent question{Text(TextId::ChildSessionSetupHeading), Text(TextId::ChildSessionSetupBody),
                                        Text(TextId::ChildSessionSetupEnable), Text(TextId::ChildSessionSetupCancel)};
    if (!ShowConfirmDialog(owner, question)) {
        return {SetupOutcome::Declined, S_OK};
    }

    HRESULT error = EnableChildSessionsInThisProcess();
    if (error == HRESULT_FROM_WIN32(ERROR_ACCESS_DENIED)) {
        error = EnableChildSessionsElevated();
    }
    if (error == HRESULT_FROM_WIN32(ERROR_CANCELLED)) {
        return {SetupOutcome::Declined, S_OK};
    }
    if (FAILED(error)) {
        return {SetupOutcome::Failed, error};
    }
    return {SetupOutcome::Enabled, S_OK};
}

bool IsElevatedSetupRequested(std::wstring_view commandLine) {
    return commandLine.find(kEnableChildSessionsArgument) != std::wstring_view::npos;
}

int RunElevatedChildSessionSetup() {
    return SUCCEEDED(EnableChildSessionsInThisProcess()) ? kElevatedSetupSucceeded : kElevatedSetupFailed;
}

}  // namespace simulator
