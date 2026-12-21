#include "Prerequisites.h"

#include <windows.h>
#include <wtsapi32.h>

#include <cwchar>

#include "AppConstants.h"
#include "ErrorText.h"

namespace simulator {
namespace {

// 讀不到登錄值時回傳 false，由呼叫端決定如何處理
bool TryReadRemoteDesktopEnabled(bool& enabled) {
    DWORD denyConnections = 1;
    DWORD valueSize = sizeof(denyConnections);
    const LSTATUS status = RegGetValueW(HKEY_LOCAL_MACHINE, kTerminalServerRegistryKey,
                                        kDenyConnectionsValueName, RRF_RT_REG_DWORD, nullptr,
                                        &denyConnections, &valueSize);
    if (status != ERROR_SUCCESS) {
        TraceFailure(L"RegGetValue(fDenyTSConnections)", HRESULT_FROM_WIN32(status));
        return false;
    }
    enabled = (denyConnections == 0);
    return true;
}

// 讀不到版本時視為非 Home，寧可多檢查一項
bool IsHomeEdition() {
    wchar_t editionId[64] = {};
    DWORD valueSize = sizeof(editionId);
    const LSTATUS status = RegGetValueW(HKEY_LOCAL_MACHINE, kWindowsVersionRegistryKey, kEditionIdValueName,
                                        RRF_RT_REG_SZ, nullptr, editionId, &valueSize);
    if (status != ERROR_SUCCESS) {
        TraceFailure(L"RegGetValue(EditionID)", HRESULT_FROM_WIN32(status));
        return false;
    }
    return wcsncmp(editionId, kHomeEditionIdPrefix, wcslen(kHomeEditionIdPrefix)) == 0;
}

bool TryReadChildSessionsEnabled(bool& enabled) {
    BOOL childSessionsEnabled = FALSE;
    if (!WTSIsChildSessionsEnabled(&childSessionsEnabled)) {
        TraceFailure(L"WTSIsChildSessionsEnabled", LastErrorAsHResult());
        return false;
    }
    enabled = (childSessionsEnabled != FALSE);
    return true;
}

}  // namespace

PrerequisiteStatus CheckPrerequisites() {
    // Home 版的 Child Session 是本機連本機，不看 fDenyTSConnections（Win11 Home 實測：值為 1 仍可連上），
    // 而 Home 的設定裡又沒有遠端桌面的開關，照樣檢查只會擋住使用者
    if (!IsHomeEdition()) {
        bool remoteDesktopEnabled = false;
        if (!TryReadRemoteDesktopEnabled(remoteDesktopEnabled)) {
            return PrerequisiteStatus::CheckFailed;
        }
        if (!remoteDesktopEnabled) {
            return PrerequisiteStatus::RemoteDesktopDisabled;
        }
    }

    bool childSessionsEnabled = false;
    if (!TryReadChildSessionsEnabled(childSessionsEnabled)) {
        return PrerequisiteStatus::CheckFailed;
    }
    if (!childSessionsEnabled) {
        return PrerequisiteStatus::ChildSessionsDisabled;
    }

    return PrerequisiteStatus::Satisfied;
}

}  // namespace simulator
