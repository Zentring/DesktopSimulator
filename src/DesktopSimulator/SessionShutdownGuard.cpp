#include "SessionShutdownGuard.h"

#include <tlhelp32.h>

#include <vector>

#include "ErrorText.h"

namespace simulator {
namespace {

// 拿不到的行程（系統行程、更高權限的行程）本來就不會拿到，不是錯誤，不記錄
bool IsExpectedAccessFailure(DWORD error) {
    return error == ERROR_ACCESS_DENIED || error == ERROR_INVALID_PARAMETER;
}

std::vector<DWORD> ListProcessesInSession(DWORD sessionId) {
    std::vector<DWORD> processIds;
    const HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) {
        TraceFailure(L"CreateToolhelp32Snapshot", LastErrorAsHResult());
        return processIds;
    }

    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    for (BOOL more = Process32FirstW(snapshot, &entry); more; more = Process32NextW(snapshot, &entry)) {
        DWORD processSession = 0;
        if (ProcessIdToSessionId(entry.th32ProcessID, &processSession) && processSession == sessionId) {
            processIds.push_back(entry.th32ProcessID);
        }
    }
    CloseHandle(snapshot);
    return processIds;
}

bool LookupShutdownPrivilege(LUID& privilege) {
    if (!LookupPrivilegeValueW(nullptr, SE_SHUTDOWN_NAME, &privilege)) {
        TraceFailure(L"LookupPrivilegeValue(SeShutdownPrivilege)", LastErrorAsHResult());
        return false;
    }
    return true;
}

void RemoveShutdownPrivilege(DWORD processId, const LUID& privilege) {
    const HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, processId);
    if (process == nullptr) {
        return;
    }
    HANDLE token = nullptr;
    const bool opened = OpenProcessToken(process, TOKEN_ADJUST_PRIVILEGES, &token) != FALSE;
    const DWORD openError = GetLastError();
    CloseHandle(process);
    if (!opened) {
        if (!IsExpectedAccessFailure(openError)) {
            TraceFailure(L"OpenProcessToken(shutdown guard)", HRESULT_FROM_WIN32(openError));
        }
        return;
    }

    TOKEN_PRIVILEGES request{};
    request.PrivilegeCount = 1;
    request.Privileges[0].Luid = privilege;
    request.Privileges[0].Attributes = SE_PRIVILEGE_REMOVED;
    if (!AdjustTokenPrivileges(token, FALSE, &request, 0, nullptr, nullptr)) {
        const DWORD adjustError = GetLastError();
        if (!IsExpectedAccessFailure(adjustError)) {
            TraceFailure(L"AdjustTokenPrivileges(shutdown guard)", HRESULT_FROM_WIN32(adjustError));
        }
    }
    CloseHandle(token);
}

}  // namespace

void SessionShutdownGuard::Apply(DWORD sessionId) {
    if (sessionId != m_sessionId) {
        m_sessionId = sessionId;
        m_handledProcesses.clear();
    }

    LUID privilege{};
    if (!LookupShutdownPrivilege(privilege)) {
        return;
    }

    const std::vector<DWORD> processIds = ListProcessesInSession(sessionId);
    std::unordered_set<DWORD> stillRunning;
    for (const DWORD processId : processIds) {
        stillRunning.insert(processId);
        if (m_handledProcesses.insert(processId).second) {
            RemoveShutdownPrivilege(processId, privilege);
        }
    }
    std::erase_if(m_handledProcesses, [&stillRunning](DWORD processId) { return !stillRunning.contains(processId); });
}

}  // namespace simulator
