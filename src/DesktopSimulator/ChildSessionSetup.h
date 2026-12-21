#pragma once

#include <windows.h>

#include <string_view>

namespace simulator {

enum class SetupOutcome {
    Enabled,
    Declined,
    Failed,
};

struct SetupResult {
    SetupOutcome outcome;
    HRESULT error;
};

// 詢問使用者是否啟用 Child Session，同意後啟用。需要系統管理員權限時，由提升權限的自身另一個執行個體代為完成
SetupResult OfferChildSessionSetup(HWND owner);

// 命令列帶有提升權限後代為啟用的旗標，表示這個執行個體只負責啟用，不開視窗
bool IsElevatedSetupRequested(std::wstring_view commandLine);

// 提升權限的執行個體的進入點，回傳值即行程結束碼
int RunElevatedChildSessionSetup();

}  // namespace simulator
