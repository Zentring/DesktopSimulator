#include <windows.h>

#include <atlbase.h>
#include <atlhost.h>

#include <format>

#include "AppConstants.h"
#include "ChildSessionSetup.h"
#include "ErrorText.h"
#include "MainWindow.h"
#include "Localization.h"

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

void ReportStartupFailure(HRESULT result) {
    const std::wstring text = simulator::FormatText(simulator::TextId::StartupFailureFormat, simulator::FormatHResult(result));
    MessageBoxW(nullptr, text.c_str(), simulator::kMainWindowTitle, MB_OK | MB_ICONERROR);
}

}  // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR commandLine, int showCommand) {
    if (simulator::IsElevatedSetupRequested(commandLine)) {
        return simulator::RunElevatedChildSessionSetup();
    }

    simulator::SetLanguage(
        simulator::ParseLanguageArgument(commandLine).value_or(simulator::DetectSystemLanguage()));

    HRESULT result = InitializeRuntime();
    if (FAILED(result)) {
        ReportStartupFailure(result);
        return simulator::kExitFailure;
    }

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
