#include <windows.h>

#include <atlbase.h>
#include <atlhost.h>

#include <format>

#include "AiAgentSetup.h"
#include "StartupAppsSuppression.h"
#include "AppConstants.h"
#include "ChildSessionSetup.h"
#include "ErrorText.h"
#include "MainWindow.h"
#include "Relaunch.h"
#include "StartupAppsWatchdog.h"
#include "Localization.h"
#include "SessionGuard.h"

namespace {

// ATL 內部（例如承載控制項的視窗）會透過全域模組物件管理鎖定計數
class SimulatorAtlModule : public ATL::CAtlExeModuleT<SimulatorAtlModule> {};
SimulatorAtlModule g_atlModule;

HRESULT InitializeRuntime() {
    const HRESULT result = OleInitialize(nullptr);
    if (FAILED(result)) {
        return simulator::Traced(result, L"OleInitialize");
    }
    if (!AtlAxWinInit()) {
        OleUninitialize();
        return simulator::Traced(E_FAIL, L"AtlAxWinInit");
    }
    return S_OK;
}

int RunMessageLoop() {
    MSG message{};
    BOOL status = 0;
    while ((status = GetMessageW(&message, nullptr, 0, 0)) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    return status == 0 ? static_cast<int>(message.wParam) : simulator::kExitFailure;
}

// 同一個登入工作階段只能有一個 Child Session，第二個視窗只會把第一個擠掉，所以只留一個模擬器
bool IsAnotherInstanceRunning() {
    // 控制代碼刻意不關閉：行程結束時系統才釋放，互斥物也就活到那時
    const HANDLE mutex = CreateMutexW(nullptr, FALSE, simulator::kSingleInstanceMutexName);
    if (mutex == nullptr) {
        // 無法判斷時放行，寧可多開也不要讓使用者打不開
        simulator::TraceFailure(L"CreateMutex(single instance)", simulator::LastErrorAsHResult());
        return false;
    }
    return GetLastError() == ERROR_ALREADY_EXISTS;
}

void BringExistingWindowToFront() {
    const HWND existing = FindWindowW(simulator::kMainWindowClassName, nullptr);
    if (existing == nullptr) {
        // 第一個還在啟動中、視窗尚未建立；它自己會顯示出來
        return;
    }
    if (IsIconic(existing)) {
        ShowWindow(existing, SW_RESTORE);
    }
    SetForegroundWindow(existing);
}

// Child Session 裡再開一個模擬器，只會讓內層嘗試連到自己所在的 session 而中斷
void ReportRunningInsideChildSession() {
    MessageBoxW(nullptr, simulator::Text(simulator::TextId::StartupInsideChildSession), simulator::kMainWindowTitle,
                MB_OK | MB_ICONINFORMATION);
}

void ReportStartupFailure(HRESULT result) {
    const std::wstring text = simulator::FormatText(simulator::TextId::StartupFailureFormat, simulator::FormatHResult(result));
    MessageBoxW(nullptr, text.c_str(), simulator::kMainWindowTitle, MB_OK | MB_ICONERROR);
}

}  // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR commandLine, int showCommand) {
    if (const std::optional<DWORD> watchedProcess = simulator::ParseWatchdogArgument(commandLine)) {
        return simulator::RunStartupAppsWatchdog(*watchedProcess);
    }

    if (simulator::IsElevatedSetupRequested(commandLine)) {
        return simulator::RunElevatedChildSessionSetup();
    }

    if (simulator::IsHeadlessInstallRequested(commandLine)) {
        return simulator::RunHeadlessInstall();
    }

    // 由舊的模擬器重新開啟時，先等它結束；否則單一實例檢查會把這個新程序當成多開而退出
    if (const std::optional<DWORD> previousProcess = simulator::ParseAfterExitArgument(commandLine)) {
        simulator::WaitForPreviousInstance(*previousProcess);
    }

    if (IsAnotherInstanceRunning()) {
        BringExistingWindowToFront();
        return 0;
    }

    simulator::SetLanguage(
        simulator::ParseLanguageArgument(commandLine).value_or(simulator::DetectSystemLanguage()));

    // 訊息要用使用者的語言顯示，所以放在語言設定之後
    if (session_guard::IsRunningInChildSession()) {
        ReportRunningInsideChildSession();
        return 0;
    }

    HRESULT result = InitializeRuntime();
    if (FAILED(result)) {
        ReportStartupFailure(result);
        return simulator::kExitFailure;
    }

    simulator::RefreshAiInstall();
    // 上次當機時若停用了自動啟動程式還沒還原，這裡補還原
    simulator::EndStartupAppsSuppression();

    int exitCode = simulator::kExitFailure;
    {
        // 視窗物件必須活到訊息迴圈結束，且早於 OleUninitialize 解構
        simulator::MainWindow mainWindow;
        result = mainWindow.Create(instance, showCommand);
        if (SUCCEEDED(result)) {
            exitCode = RunMessageLoop();
        } else {
            ReportStartupFailure(result);
        }
    }

    OleUninitialize();
    return exitCode;
}
