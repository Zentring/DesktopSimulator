#include "Prerequisites.h"

#include <windows.h>
#include <wtsapi32.h>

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
    bool remoteDesktopEnabled = false;
    if (!TryReadRemoteDesktopEnabled(remoteDesktopEnabled)) {
        return PrerequisiteStatus::CheckFailed;
    }
    if (!remoteDesktopEnabled) {
        return PrerequisiteStatus::RemoteDesktopDisabled;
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
